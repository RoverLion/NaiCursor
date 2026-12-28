"""Package data and build inputs separately. Run from the repository root."""
from pathlib import Path
import argparse
import os
import re
import shutil
import subprocess
from zipfile import ZipFile, ZIP_DEFLATED

root = Path(__file__).resolve().parents[1]
cli = argparse.ArgumentParser()
cli.add_argument("--installer", action="store_true", help="Also compile Windows Setup with NSIS 3")
args = cli.parse_args()
dist = root / "dist"
files = [dist/"使用说明.txt",dist/"chirp.wav"]
manifest = (root/"src"/"pose_names.h").read_text(encoding="utf-8")
# Match the same files[] initializer used by the macOS --assets command.
table = re.search(r'\bfiles\[\]\s*=\s*\{([^}]*)\}\s*;', manifest)
if not table:
    raise SystemExit("Missing files[] in src/pose_names.h")
entries = [s.strip() for s in table[1].strip().removesuffix(",").split(",")]
if not all(re.fullmatch(r'"[a-z0-9]+\.png"', s) for s in entries):
    raise SystemExit("Invalid PNG name in src/pose_names.h")
names = [s[1:-1] for s in entries]
if names[0] != "idle.png" or len(set(names)) != len(names):
    raise SystemExit("Expected idle.png first and unique entries in src/pose_names.h")
files += [dist/"Characters"/"Nailoong"/name for name in names]
exe = dist / "TailCursor.exe"

def make(name, inputs, base):
    target = root / (name + ".zip")
    with ZipFile(target,"w",compression=ZIP_DEFLATED,compresslevel=9) as z:
        for p in inputs:
            assert p.is_file() and p.stat().st_size, p
            z.write(p, "TailCursor/"+p.relative_to(base).as_posix())
    with ZipFile(target,"r") as z:
        assert z.testzip() is None
        assert len(z.namelist()) == len(inputs)
        for p in inputs:
            assert z.read("TailCursor/"+p.relative_to(base).as_posix()) == p.read_bytes()
    print(target.name, target.stat().st_size, len(inputs), "files, byte check OK")

def installer(payload):
    # The same allowlist controls the ZIP, installation and uninstallation.
    # Never pack arbitrary files from the local Characters directory.
    rc = (root/"src"/"pet.rc").read_text(encoding="utf-8")
    version = re.search(r'VALUE "ProductVersion", "(\d+\.\d+\.\d+)',rc)[1]
    size = sum(p.stat().st_size for p in payload)
    size += 150*1024  # approximate space for the uninstaller
    lines = [f'!define VERSION "{version}"',f'!define SIZE_KB {(size+1023)//1024}',
             "!macro InstallPayload"]
    remove = ["!macro RemovePayload"]
    last = None
    for p in payload:
        if last != p.parent:
            suffix = "" if p.parent==dist else "\\"+str(p.parent.relative_to(dist))
            lines.append(f'SetOutPath "$INSTDIR{suffix}"')
            last = p.parent
        lines.append(f'File "{p.relative_to(root)}"')
        remove.append(f'Delete "$INSTDIR\\{p.relative_to(dist)}"')
    manifest = root/"build"/"windows-files.nsh"
    manifest.parent.mkdir(exist_ok=True)
    manifest.write_text("\n".join(lines+["!macroend"]+remove+["!macroend",""]),encoding="utf-8-sig")
    portable = root/"build/nsis/nsis-bundle/windows/makensis.exe"
    compiler = os.environ.get("MAKENSIS") or (portable if portable.is_file() else shutil.which("makensis"))
    if not compiler:
        raise SystemExit("Set MAKENSIS to the path to makensis.exe (NSIS 3).")
    tool = Path(compiler).resolve(strict=True)
    env = dict(os.environ, NSISDIR=str(tool.parent))
    subprocess.run([str(tool),"/NOCD","/INPUTCHARSET","UTF8","/V3","tools/setup.nsi"],
                   cwd=root,env=env,check=True)

make("TailCursor-Windows-x64",[exe]+files,dist)
if args.installer:
    installer([exe]+files)
src = [root/"build.cmd",root/"README.md",root/"art"/"prompts.md"]
src += [root/p for p in ("Preview.gif","Idle.gif","Glance.gif","Push.gif","docs/coffee.jpg",".gitattributes")]
src += [root/"art"/p for p in ("Nailoong.png","Idle.png","Moves.png","Rest.png","Acting.png","Arms.png","Gestures.png","Stride.png","Swing.png","Recovery.png","Settle.png")]
src += sorted(p for p in (root/"mac").iterdir() if p.suffix in (".mm",".h",".plist",".sh"))
src += sorted(p for p in (root/"src").iterdir() if p.suffix in (".cpp",".h",".rc",".ico",".manifest"))
src += sorted(p for p in (root/"tools").iterdir() if p.suffix in (".cpp",".cjs",".py",".nsi"))
make("TailCursor-Source",src+files,root)
