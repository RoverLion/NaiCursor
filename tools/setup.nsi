; Compile from the repository root with python tools/release.py --installer.
; Only the portable build's manifest is installed and removed.
Unicode true
RequestExecutionLevel user
ManifestDPIAware true
SetCompressor /SOLID lzma
SetCompressorDictSize 8
SetDatablockOptimize on
!include "MUI2.nsh"
!include "x64.nsh"
!include "WinVer.nsh"
!include "build\windows-files.nsh"

!define APP "奶蛙小精灵（鼠标伴侣）"
!define ENTRY "Software\Microsoft\Windows\CurrentVersion\Uninstall\TailCursor"
!define SHORTCUT "奶蛙小精灵.lnk"
Name "${APP}"
OutFile "TailCursor-Windows-Setup.exe"
InstallDir "$LOCALAPPDATA\Programs\TailCursor"
InstallDirRegKey HKCU "${ENTRY}" "InstallLocation"
VIProductVersion "${VERSION}.0"
VIAddVersionKey /LANG=2052 "ProductName" "${APP}"
VIAddVersionKey /LANG=2052 "ProductVersion" "${VERSION}"
VIAddVersionKey /LANG=2052 "FileVersion" "${VERSION}"
VIAddVersionKey /LANG=2052 "FileDescription" "奶蛙小精灵安装程序"
VIAddVersionKey /LANG=2052 "CompanyName" "RoverLion"
VIAddVersionKey /LANG=2052 "LegalCopyright" "TailCursor software © RoverLion"
BrandingText "TailCursor   v${VERSION}"
AutoCloseWindow true
InstallButtonText "一键安装"
!define MUI_ICON "src\pet.ico"
!define MUI_UNICON "src\pet.ico"
!define MUI_PAGE_HEADER_TEXT "安装奶蛙小精灵"
!define MUI_PAGE_HEADER_SUBTEXT "鼠标伴侣  ·  Windows x64"
!define MUI_DIRECTORYPAGE_TEXT_TOP "使用默认位置，或点「浏览」选择其他文件夹。$\r$\n$\r$\n安装后会创建桌面和开始菜单快捷方式，自动打开奶蛙小精灵。"
!define MUI_DIRECTORYPAGE_TEXT_DESTINATION "安装位置"
!define MUI_PAGE_CUSTOMFUNCTION_LEAVE VerifyDestination
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!define MUI_UNCONFIRMPAGE_TEXT_TOP "将移除奶蛙小精灵和快捷方式。你的设置和自定义角色会保留。"
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "SimpChinese"

!macro reject message
  MessageBox MB_ICONEXCLAMATION|MB_OK "${message}" /SD IDOK
  SetErrorLevel 2
  Abort
!macroend

; Preserve any shortcut with the same name that predates this installation.
!macro shortcut folder flag
  ${IfNot} ${FileExists} "${folder}\${SHORTCUT}"
    ClearErrors
    CreateShortcut "${folder}\${SHORTCUT}" "$INSTDIR\TailCursor.exe"
    ${IfNot} ${Errors}
      WriteRegDWORD HKCU "${ENTRY}" "${flag}" 1
    ${EndIf}
  ${EndIf}
!macroend
!macro removeShortcut folder flag
  ReadRegDWORD $0 HKCU "${ENTRY}" "${flag}"
  ${If} $0 == 1
    Delete "${folder}\${SHORTCUT}"
  ${EndIf}
!macroend

Function .onInit
  SetShellVarContext current
  ${IfNot} ${RunningX64}
    !insertmacro reject "请选择运行 64 位 Windows 的电脑。"
  ${EndIf}
  ${IfNot} ${AtLeastWaaS} 1703
    !insertmacro reject "需要 Windows 10 版本 1703 或更新的系统。"
  ${EndIf}
FunctionEnd

; Avoid following directory junctions in the payload tree or removing
; files from a different installation if an uninstaller has been copied.
!macro checkTree
  !insertmacro checkLink "$INSTDIR"
  !insertmacro checkLink "$INSTDIR\Characters"
  !insertmacro checkLink "$INSTDIR\Characters\Nailoong"
!macroend
!macro checkLink path
  System::Call 'kernel32::GetFileAttributesW(w "${path}") i.r1'
  ${If} $1 != -1
    IntOp $1 $1 & 0x400
    ${If} $1 != 0
      !insertmacro reject "安装目录包含链接，请改用普通文件夹。"
    ${EndIf}
  ${EndIf}
!macroend

; Do not modify a live installation. A separate portable instance is
; unaffected during silent installation or removal.
!macro checkUnlocked
  ${If} ${FileExists} "$INSTDIR\TailCursor.exe"
    System::Call 'kernel32::CreateFileW(w "$INSTDIR\TailCursor.exe", i 0x40000000, i 7, p 0, i 3, i 0, p 0) p.r1'
    ${If} $1 == -1
      !insertmacro reject "无法更新程序文件。请先从托盘退出奶蛙小精灵，并确认文件夹可写。"
    ${EndIf}
    System::Call 'kernel32::CloseHandle(p r1)'
  ${EndIf}
!macroend

Function VerifyDestination
  StrLen $0 $INSTDIR
  ${If} $0 > 200
    !insertmacro reject "安装路径过长，请选择更短的文件夹路径。"
  ${EndIf}
  !insertmacro checkTree
  ReadRegStr $0 HKCU "${ENTRY}" "InstallLocation"
  ${If} $0 != $INSTDIR
    ${If} $0 != ""
    ${AndIf} ${FileExists} "$0\Uninstall.exe"
      !insertmacro reject "已安装在 $0。要更换位置，请先卸载原版本。"
    ${EndIf}
    ${If} ${FileExists} "$INSTDIR\TailCursor.exe"
    ${OrIf} ${FileExists} "$INSTDIR\Uninstall.exe"
    ${OrIf} ${FileExists} "$INSTDIR\chirp.wav"
    ${OrIf} ${FileExists} "$INSTDIR\使用说明.txt"
    ${OrIf} ${FileExists} "$INSTDIR\Characters\Nailoong\*.*"
      !insertmacro reject "这个位置已有同名文件，可能是免安装版。请选择新的安装文件夹。"
    ${EndIf}
  ${EndIf}
  !insertmacro checkUnlocked
  ClearErrors
  CreateDirectory "$INSTDIR"
  GetTempFileName $1 "$INSTDIR"
  ${If} ${Errors}
    !insertmacro reject "无法写入该文件夹，请选择当前用户可写的位置。"
  ${EndIf}
  Delete "$1"
  SetErrorLevel 0
FunctionEnd

Section "奶蛙小精灵"
  ; /S skips page callbacks. Apply exactly the same checks in that mode.
  IfSilent 0 +2
  Call VerifyDestination
  SetOutPath "$INSTDIR"
  !insertmacro InstallPayload
  SetOutPath "$INSTDIR"
  ClearErrors
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  WriteRegStr HKCU "${ENTRY}" "DisplayName" "${APP}"
  WriteRegStr HKCU "${ENTRY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "${ENTRY}" "Publisher" "RoverLion"
  WriteRegStr HKCU "${ENTRY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${ENTRY}" "DisplayIcon" "$INSTDIR\TailCursor.exe,0"
  WriteRegStr HKCU "${ENTRY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKCU "${ENTRY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
  WriteRegDWORD HKCU "${ENTRY}" "EstimatedSize" ${SIZE_KB}
  WriteRegDWORD HKCU "${ENTRY}" "NoModify" 1
  WriteRegDWORD HKCU "${ENTRY}" "NoRepair" 1
  ${If} ${Errors}
    !insertmacro reject "未能注册卸载程序。请检查当前用户权限。"
  ${EndIf}
  !insertmacro shortcut "$SMPROGRAMS" "MenuShortcut"
  !insertmacro shortcut "$DESKTOP" "DesktopShortcut"
  IfSilent +2
  Exec '"$INSTDIR\TailCursor.exe" --replace'
SectionEnd

Function un.onInit
  SetShellVarContext current
  ReadRegStr $0 HKCU "${ENTRY}" "InstallLocation"
  ${If} $0 != $INSTDIR
    !insertmacro reject "请从 Windows 的「已安装的应用」中卸载当前版本。"
  ${EndIf}
  !insertmacro checkTree
FunctionEnd

Section "Uninstall"
  !insertmacro checkUnlocked
  ClearErrors
  !insertmacro RemovePayload
  ${If} ${Errors}
    !insertmacro reject "部分文件无法移除。请关闭占用文件的程序后重新运行卸载程序。"
  ${EndIf}
  !insertmacro removeShortcut "$SMPROGRAMS" "MenuShortcut"
  !insertmacro removeShortcut "$DESKTOP" "DesktopShortcut"
  DeleteRegKey HKCU "${ENTRY}"
  Delete "$INSTDIR\Uninstall.exe"
  ; Non-recursive removal leaves custom packs and user files alone.
  RMDir "$INSTDIR\Characters\Nailoong"
  RMDir "$INSTDIR\Characters"
  RMDir "$INSTDIR"
SectionEnd
