Unicode true
!include "MUI2.nsh"
!include "x64.nsh"
!cd "../.."
Name "Kaskade ${VERSION}"
OutFile "dist/Kaskade-${VERSION}-Windows-Setup.exe"
RequestExecutionLevel admin
SetCompressor /SOLID lzma
InstallDir "$PROGRAMFILES64\Kaskade"
VIProductVersion "${VERSION}.0"
VIAddVersionKey "ProductName" "Kaskade"
VIAddVersionKey "FileDescription" "Kaskade VST3 Setup"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "LegalCopyright" ""
!define UNKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\Kaskade"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "German"
!insertmacro MUI_LANGUAGE "English"

Function .onInit
  ${IfNot} ${RunningX64}
    MessageBox MB_ICONSTOP "Kaskade: 64-Bit-Windows / 64-bit Windows"
    Abort
  ${EndIf}
  SetRegView 64
FunctionEnd
Function un.onInit
  SetRegView 64
FunctionEnd

Section
  SetShellVarContext all
  ClearErrors
  SetOutPath "$COMMONFILES64\VST3\Kaskade.vst3\Contents\x86_64-win"
  File "bin/Kaskade.vst3/Contents/x86_64-win/Kaskade.vst3"
  SetOutPath "$INSTDIR"
  File "README.md"
  File "licenses/DPF-ISC.txt"
  File "licenses/FiraSans-OFL.txt"
  SetOutPath "$INSTDIR\tools"
  File "tools/1_Wellen.mid"
  File "tools/2_Regler.mid"
  File "tools/3_Feinmessung.mid"
  File "tools/wellen_auslesen.py"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  WriteRegStr HKLM "${UNKEY}" "DisplayName" "Kaskade (VST3)"
  WriteRegStr HKLM "${UNKEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKLM "${UNKEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegDWORD HKLM "${UNKEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNKEY}" "NoRepair" 1
SectionEnd

Section "Uninstall"
  SetShellVarContext all
  Delete "$COMMONFILES64\VST3\Kaskade.vst3\Contents\x86_64-win\Kaskade.vst3"
  RMDir "$COMMONFILES64\VST3\Kaskade.vst3\Contents\x86_64-win"
  RMDir "$COMMONFILES64\VST3\Kaskade.vst3\Contents"
  RMDir "$COMMONFILES64\VST3\Kaskade.vst3"
  Delete "$INSTDIR\tools\1_Wellen.mid"
  Delete "$INSTDIR\tools\2_Regler.mid"
  Delete "$INSTDIR\tools\3_Feinmessung.mid"
  Delete "$INSTDIR\tools\wellen_auslesen.py"
  RMDir "$INSTDIR\tools"
  Delete "$INSTDIR\README.md"
  Delete "$INSTDIR\DPF-ISC.txt"
  Delete "$INSTDIR\FiraSans-OFL.txt"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
  DeleteRegKey HKLM "${UNKEY}"
SectionEnd
