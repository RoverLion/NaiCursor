#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/mac
staging=$(mktemp -d build/mac/stage.XXXXXX)
app="$staging/TailCursor.app"
resources="$app/Contents/Resources"
exe="$app/Contents/MacOS/TailCursor"
out=TailCursor-macOS-universal.zip
mkdir -p "$app/Contents/MacOS" "$resources/Characters/Nailoong"
cp mac/Info.plist "$app/Contents/"
plutil -lint "$app/Contents/Info.plist"
xcrun clang++ -std=c++17 -O2 -fobjc-arc -Wall -Wextra \
  -mmacosx-version-min=11.0 -arch arm64 -arch x86_64 mac/TailCursor.mm \
  -framework AppKit -framework Foundation -framework CoreGraphics -framework Carbon \
  -framework CoreAudio -framework ImageIO -framework CoreFoundation -o "$exe"
lipo "$exe" -verify_arch arm64 x86_64

# Only emit names from the compiled-in asset manifest. Never bundle user packs.
cp dist/chirp.wav "$resources/"
"$exe" --assets > "$staging/images.txt"
while IFS= read -r png; do
  cp "dist/Characters/Nailoong/$png" "$resources/Characters/Nailoong/"
done < "$staging/images.txt"

icons="$staging/TailCursor.iconset"
mkdir -p "$icons"
for n in 16 32 128 256 512; do
  for scale in 1 2; do
    suffix=''
    if [[ $scale == 2 ]]; then suffix='@2x'; fi
    side=$((n*scale))
    sips -z "$side" "$side" "$resources/Characters/Nailoong/idle.png" \
      --out "$icons/icon_${n}x${n}${suffix}.png" >/dev/null
  done
done
iconutil -c icns "$icons" -o "$resources/TailCursor.icns"
codesign --force --sign - --timestamp=none "$app"
codesign --verify --strict "$app"
"$exe" --check

# Keep the app inside the signed installer so it can also be launched from a
# read-only or translocated disk image. Both builds use the same app payload.
image="$staging/image"
installer="$image/安装奶蛙小精灵.app"
contents="$installer/Contents"
setup="$contents/MacOS/TailCursorSetup"
dmg=TailCursor-macOS-Setup.dmg
mkdir -p "$contents/MacOS" "$contents/Resources" "$contents/Helpers"
cp "$app/Contents/Info.plist" "$contents/"
cp "$resources/TailCursor.icns" "$contents/Resources/"
ditto "$app" "$contents/Helpers/TailCursor.app"
plist="$contents/Info.plist"
plutil -replace CFBundleIdentifier -string com.roverlion.tailcursor.setup "$plist"
plutil -replace CFBundleExecutable -string TailCursorSetup "$plist"
plutil -replace CFBundleName -string '安装奶蛙小精灵' "$plist"
plutil -replace CFBundleDisplayName -string '安装奶蛙小精灵' "$plist"
plutil -remove LSUIElement "$plist"
plutil -lint "$plist"
xcrun clang++ -std=c++17 -O2 -fobjc-arc -Wall -Wextra \
  -mmacosx-version-min=11.0 -arch arm64 -arch x86_64 mac/Installer.mm \
  -framework AppKit -framework Foundation -framework Security -o "$setup"
lipo "$setup" -verify_arch arm64 x86_64
codesign --force --sign - --timestamp=none "$installer"
codesign --verify --deep --strict "$installer"
"$setup" --check
hdiutil create -volname '奶蛙小精灵' -fs HFS+ -srcfolder "$image" -format UDZO "$staging/$dmg"
hdiutil verify "$staging/$dmg"

# Keep the last working build until the replacement passes its smoke test.
if [[ -d build/mac/TailCursor.app ]]; then
  mv build/mac/TailCursor.app "$staging/previous.app"
fi
mv "$app" build/mac/TailCursor.app
ditto -c -k --sequesterRsrc --keepParent build/mac/TailCursor.app "$staging/$out"
mv "$staging/$out" "$out"
mv "$staging/$dmg" "$dmg"
echo "$out"
echo "$dmg"
