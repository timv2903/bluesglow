; Bluesglow - Windows installer (NSIS 3)
;
; Built by packaging/build-release.sh:
;   makensis -DVERSION=<version> -DSRCDIR=<folder with bluesglow.clap, bluesglow.vst3, README.txt, LICENSE.txt> \
;            -DOUTFILE=<setup.exe> bluesglow.nsi
;
; Installs into the standard plugin folders that every Windows DAW scans, or into those one chooses:
;   C:\Program Files\Common Files\CLAP\bluesglow.clap
;   C:\Program Files\Common Files\VST3\bluesglow.vst3
; and registers an uninstaller in "Apps & Features", together with the folders: the next version suggests them
; again, and the uninstaller finds the plugins there. A plugin that goes to another folder than before is taken
; away from the old one, or the DAW would find two. User presets in %APPDATA%\Bluesglow are never touched.
;
; Up to 13.0.0 the plugin was called Bluesface. A DAW takes both for the same plugin, so the installer takes over the
; folders of the old one and removes it. Its presets in %APPDATA%\Bluesface stay, the plugin copies them.
;
; Without a window: setup.exe /S /CLAPDIR="D:\My plugins\CLAP" /VST3DIR="D:\My plugins\VST3"
; Checked by tests/installer_test.sh.

; native 64-bit installer: the plugins are 64-bit only, and no file system redirection applies
Target amd64-unicode
SetCompressor /SOLID lzma

!ifndef VERSION
  !error "VERSION not defined"
!endif
!ifndef SRCDIR
  !error "SRCDIR not defined"
!endif
!ifndef OUTFILE
  !define OUTFILE "Bluesglow-${VERSION}-Windows-Setup.exe"
!endif

!include MUI2.nsh
!include nsDialogs.nsh
!include WinMessages.nsh
!include FileFunc.nsh
!include Sections.nsh
!include x64.nsh
!include LogicLib.nsh

!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\Bluesglow"
!define BEFORE_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\Bluesface"
!define CLAP_STANDARD "$COMMONFILES64\CLAP"
!define VST3_STANDARD "$COMMONFILES64\VST3"

Var ClapDir      ; where the plugins go
Var Vst3Dir
Var OldClapDir   ; where the installed version has them
Var OldVst3Dir
Var BeforeClapDir   ; where Bluesface has them, empty: there is none
Var BeforeVst3Dir
Var BeforeDir
Var ClapField    ; the page
Var Vst3Field
Var ClapWanted
Var Vst3Wanted

Name "Bluesglow ${VERSION}"
OutFile "${OUTFILE}"
InstallDir "$PROGRAMFILES64\Bluesglow"
RequestExecutionLevel admin
ShowInstDetails show
ShowUninstDetails show
BrandingText "Bluesglow ${VERSION}"

VIProductVersion "${VERSION}.0"
VIAddVersionKey /LANG=0 "ProductName" "Bluesglow"
VIAddVersionKey /LANG=0 "FileDescription" "Bluesglow Blues Amp Suite Installer"
VIAddVersionKey /LANG=0 "FileVersion" "${VERSION}"
VIAddVersionKey /LANG=0 "ProductVersion" "${VERSION}"
VIAddVersionKey /LANG=0 "LegalCopyright" "ISC License"

!define MUI_ABORTWARNING
!define MUI_COMPONENTSPAGE_SMALLDESC
!define MUI_FINISHPAGE_SHOWREADME "$INSTDIR\README.txt"
!define MUI_FINISHPAGE_SHOWREADME_NOTCHECKED

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${SRCDIR}\LICENSE.txt"
!insertmacro MUI_PAGE_COMPONENTS
Page custom foldersShow foldersLeave
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

LangString TXT_NEED64   ${LANG_ENGLISH} "Bluesglow requires 64-bit Windows."
LangString TXT_CLAP     ${LANG_ENGLISH} "CLAP plugin (recommended for Reaper, Bitwig)"
LangString TXT_VST3     ${LANG_ENGLISH} "VST3 plugin (Cubase, Studio One, Ableton Live, FL Studio, Reaper and others)"
LangString TXT_FOLDERS  ${LANG_ENGLISH} "Plugin Folders"
LangString TXT_WHERE    ${LANG_ENGLISH} "Choose the folders for the plugins."
LangString TXT_ADVICE   ${LANG_ENGLISH} "Every DAW looks for plugins in the standard folders. If you choose others, add them to the plugin folders in the settings of your DAW. Some DAWs, such as Cubase, may find VST3 plugins only in the standard folder."
LangString TXT_BROWSE   ${LANG_ENGLISH} "Browse..."
LangString TXT_STANDARD ${LANG_ENGLISH} "Standard folders"
LangString TXT_PICKCLAP ${LANG_ENGLISH} "Folder for the CLAP plugin:"
LangString TXT_PICKVST3 ${LANG_ENGLISH} "Folder for the VST3 plugin:"
LangString TXT_BADCLAP  ${LANG_ENGLISH} "Please enter a complete folder for the CLAP plugin, for example D:\Plugins\CLAP"
LangString TXT_BADVST3  ${LANG_ENGLISH} "Please enter a complete folder for the VST3 plugin, for example D:\Plugins\VST3"
LangString TXT_NOFOLDER ${LANG_ENGLISH} "This folder cannot be created:"
LangString TXT_IN_USE   ${LANG_ENGLISH} "The installed plugin is in use. Please close your DAW and try again. Otherwise it stays where it is, and your DAW finds two of them:"

; ---------------------------------------------------------------- folders of the installed version
; $0: a folder as it was typed. Out: without quotes, blanks and "\" around it; empty if it is not a complete one
!macro CLEAN_FOLDER UN
Function ${UN}cleanFolder
  Push $1
  Push $2
  ${Do}   ; in front
    StrCpy $1 $0 1
    ${If} $1 == " "
    ${OrIf} $1 == '"'
      StrCpy $0 $0 "" 1
    ${Else}
      ${ExitDo}
    ${EndIf}
  ${Loop}
  ${Do}   ; behind
    StrCpy $1 $0 1 -1
    ${If} $1 == " "
    ${OrIf} $1 == '"'
    ${OrIf} $1 == "\"
      StrCpy $0 $0 -1
    ${Else}
      ${ExitDo}
    ${EndIf}
  ${Loop}
  StrCpy $1 $0 2     ; \\server\share
  StrCpy $2 $0 2 1   ; D:\folder
  ${If} $1 != "\\"
  ${AndIf} $2 != ":\"
    StrCpy $0 ""
  ${EndIf}
  Pop $2
  Pop $1
FunctionEnd
!macroend
!insertmacro CLEAN_FOLDER ""
!insertmacro CLEAN_FOLDER "un."

; versions up to 10.0 did not write them down: they are the standard ones
!macro READ_FOLDER UN KEY NAME DIR STANDARD
  ReadRegStr $0 HKLM "${KEY}" "${NAME}"
  Call ${UN}cleanFolder
  StrCpy ${DIR} $0
  ${If} ${DIR} == ""
    StrCpy ${DIR} "${STANDARD}"
  ${EndIf}
!macroend

; ---------------------------------------------------------------- what is installed
; the plugin leaves its old folder first: written in another way that may be the same as the new one
!macro LEAVE_OLD_FOLDER OLD NEW FILE
  ${If} "${OLD}" != "${NEW}"
  ${AndIf} ${FileExists} "${OLD}\${FILE}"
    ${Do}
      RMDir /r "${OLD}\${FILE}"
      Delete "${OLD}\${FILE}"
      ${IfNot} ${FileExists} "${OLD}\${FILE}"
        DetailPrint "Removed: ${OLD}\${FILE}"
        ${ExitDo}
      ${EndIf}
      ${If} ${Cmd} `MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "$(TXT_IN_USE)$\n$\n${OLD}\${FILE}" /SD IDCANCEL IDCANCEL`
        ${ExitDo}
      ${EndIf}
    ${Loop}
  ${EndIf}
!macroend

Section "CLAP" SecClap
  !insertmacro LEAVE_OLD_FOLDER $OldClapDir $ClapDir bluesglow.clap
  !insertmacro LEAVE_OLD_FOLDER $BeforeClapDir "" bluesface.clap
  SetOutPath "$ClapDir"
  File "${SRCDIR}\bluesglow.clap"
  WriteRegStr HKLM "${UNINST_KEY}" "ClapDir" "$ClapDir"
SectionEnd

Section "VST3" SecVst3
  !insertmacro LEAVE_OLD_FOLDER $OldVst3Dir $Vst3Dir bluesglow.vst3
  !insertmacro LEAVE_OLD_FOLDER $BeforeVst3Dir "" bluesface.vst3
  ; replace an older bundle completely
  RMDir /r "$Vst3Dir\bluesglow.vst3"
  SetOutPath "$Vst3Dir"
  File /r "${SRCDIR}\bluesglow.vst3"
  WriteRegStr HKLM "${UNINST_KEY}" "Vst3Dir" "$Vst3Dir"
SectionEnd

Section "-Uninstaller"
  SetOutPath "$INSTDIR"
  File "${SRCDIR}\README.txt"
  Delete "$INSTDIR\LIESMICH.txt"   ; the readme of versions up to 6.2.0
  File "${SRCDIR}\LICENSE.txt"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  WriteRegStr   HKLM "${UNINST_KEY}" "DisplayName"          "Bluesglow ${VERSION} (CLAP/VST3)"
  WriteRegStr   HKLM "${UNINST_KEY}" "DisplayVersion"       "${VERSION}"
  WriteRegStr   HKLM "${UNINST_KEY}" "Publisher"            "timv2903"
  WriteRegStr   HKLM "${UNINST_KEY}" "InstallLocation"      "$INSTDIR"
  WriteRegStr   HKLM "${UNINST_KEY}" "UninstallString"      '"$INSTDIR\Uninstall.exe"'
  WriteRegStr   HKLM "${UNINST_KEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
  WriteRegDWORD HKLM "${UNINST_KEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNINST_KEY}" "NoRepair" 1
  StrCpy $0 0   ; KB
  ${If} ${SectionIsSelected} ${SecClap}
    SectionGetSize ${SecClap} $1
    IntOp $0 $0 + $1
  ${EndIf}
  ${If} ${SectionIsSelected} ${SecVst3}
    SectionGetSize ${SecVst3} $1
    IntOp $0 $0 + $1
  ${EndIf}
  WriteRegDWORD HKLM "${UNINST_KEY}" "EstimatedSize" $0

  ; the entry of Bluesface goes once nothing of it is left. One of its plugins stays if only the other one was
  ; installed now, and with it the way to uninstall it
  ${If} $BeforeDir != ""
  ${AndIfNot} ${FileExists} "$BeforeClapDir\bluesface.clap"
  ${AndIfNot} ${FileExists} "$BeforeVst3Dir\bluesface.vst3"
    Delete "$BeforeDir\README.txt"
    Delete "$BeforeDir\LIESMICH.txt"
    Delete "$BeforeDir\LICENSE.txt"
    Delete "$BeforeDir\Uninstall.exe"
    RMDir "$BeforeDir"
    DeleteRegKey HKLM "${BEFORE_KEY}"
    DetailPrint "Removed: Bluesface, the plugin under its old name"
  ${EndIf}
SectionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${SecClap} $(TXT_CLAP)
  !insertmacro MUI_DESCRIPTION_TEXT ${SecVst3} $(TXT_VST3)
!insertmacro MUI_FUNCTION_DESCRIPTION_END

!macro FOLDER_OPTION OPTION DIR
  ${GetParameters} $R0
  ClearErrors
  ${GetOptions} $R0 "${OPTION}" $0
  ${IfNot} ${Errors}
    Call cleanFolder
    ${If} $0 == ""
      SetErrorLevel 2
      Abort
    ${EndIf}
    StrCpy ${DIR} $0
  ${EndIf}
!macroend

Function .onInit
  ${IfNot} ${RunningX64}
    MessageBox MB_ICONSTOP $(TXT_NEED64)
    Abort
  ${EndIf}
  SetRegView 64
  ReadRegStr $0 HKLM "${BEFORE_KEY}" "InstallLocation"
  Call cleanFolder
  StrCpy $BeforeDir $0
  !insertmacro READ_FOLDER "" "${BEFORE_KEY}" "ClapDir" $BeforeClapDir "${CLAP_STANDARD}"
  !insertmacro READ_FOLDER "" "${BEFORE_KEY}" "Vst3Dir" $BeforeVst3Dir "${VST3_STANDARD}"
  !insertmacro READ_FOLDER "" "${UNINST_KEY}" "ClapDir" $OldClapDir $BeforeClapDir
  !insertmacro READ_FOLDER "" "${UNINST_KEY}" "Vst3Dir" $OldVst3Dir $BeforeVst3Dir
  StrCpy $ClapDir $OldClapDir
  StrCpy $Vst3Dir $OldVst3Dir
  !insertmacro FOLDER_OPTION "/CLAPDIR=" $ClapDir
  !insertmacro FOLDER_OPTION "/VST3DIR=" $Vst3Dir
FunctionEnd

Function .onSelChange
  SectionGetFlags ${SecClap} $0
  SectionGetFlags ${SecVst3} $1
  IntOp $0 $0 & ${SF_SELECTED}
  IntOp $1 $1 & ${SF_SELECTED}
  IntOp $0 $0 | $1
  ${If} $0 == 0
    GetDlgItem $2 $HWNDPARENT 1
    EnableWindow $2 0
  ${Else}
    GetDlgItem $2 $HWNDPARENT 1
    EnableWindow $2 1
  ${EndIf}
FunctionEnd

; ---------------------------------------------------------------- the page with the folders
; one row: name, field, button. A format that is not wanted is grey
!macro FOLDER_ROW Y TITLE DIR FIELD WANTED BROWSE
  ${NSD_CreateLabel} 0 ${Y}u 100% 10u "${TITLE}"
  Pop $0
  EnableWindow $0 ${WANTED}
  IntOp $1 ${Y} + 11
  ${NSD_CreateDirRequest} 0 $1u 232u 13u "${DIR}"
  Pop ${FIELD}
  EnableWindow ${FIELD} ${WANTED}
  IntOp $1 ${Y} + 10
  ${NSD_CreateBrowseButton} 238u $1u 62u 15u "$(TXT_BROWSE)"
  Pop $0
  EnableWindow $0 ${WANTED}
  ${NSD_OnClick} $0 ${BROWSE}
!macroend

Function foldersShow
  SectionGetFlags ${SecClap} $ClapWanted
  SectionGetFlags ${SecVst3} $Vst3Wanted
  IntOp $ClapWanted $ClapWanted & ${SF_SELECTED}
  IntOp $Vst3Wanted $Vst3Wanted & ${SF_SELECTED}
  !insertmacro MUI_HEADER_TEXT "$(TXT_FOLDERS)" "$(TXT_WHERE)"
  nsDialogs::Create 1018
  Pop $0
  ${If} $0 == error
    Abort
  ${EndIf}
  !insertmacro FOLDER_ROW 0 "CLAP" $ClapDir $ClapField $ClapWanted browseClap
  !insertmacro FOLDER_ROW 34 "VST3" $Vst3Dir $Vst3Field $Vst3Wanted browseVst3
  ${NSD_CreateButton} 0 67u 82u 15u "$(TXT_STANDARD)"
  Pop $0
  ${NSD_OnClick} $0 standardFolders
  ${NSD_CreateLabel} 0 94u 100% 42u "$(TXT_ADVICE)"
  Pop $0
  nsDialogs::Show
FunctionEnd

!macro BROWSE FIELD TEXT
  Pop $0   ; the button
  ${NSD_GetText} ${FIELD} $1
  nsDialogs::SelectFolderDialog "${TEXT}" "$1"
  Pop $1
  ${If} $1 != error
    ${NSD_SetText} ${FIELD} "$1"
  ${EndIf}
!macroend
Function browseClap
  !insertmacro BROWSE $ClapField "$(TXT_PICKCLAP)"
FunctionEnd
Function browseVst3
  !insertmacro BROWSE $Vst3Field "$(TXT_PICKVST3)"
FunctionEnd
Function standardFolders
  Pop $0
  ${NSD_SetText} $ClapField "${CLAP_STANDARD}"
  ${NSD_SetText} $Vst3Field "${VST3_STANDARD}"
FunctionEnd

!macro TAKE_FOLDER WANTED FIELD DIR BAD
  ${If} ${WANTED} <> 0
    ${NSD_GetText} ${FIELD} $0
    Call cleanFolder
    ${If} $0 == ""
      MessageBox MB_ICONEXCLAMATION "${BAD}"
      ${NSD_SetFocus} ${FIELD}
      Abort
    ${EndIf}
    ClearErrors
    CreateDirectory "$0"
    ${IfNot} ${FileExists} "$0\*.*"
      MessageBox MB_ICONEXCLAMATION "$(TXT_NOFOLDER)$\n$\n$0"
      ${NSD_SetFocus} ${FIELD}
      Abort
    ${EndIf}
    StrCpy ${DIR} $0
  ${EndIf}
!macroend
Function foldersLeave
  !insertmacro TAKE_FOLDER $ClapWanted $ClapField $ClapDir "$(TXT_BADCLAP)"
  !insertmacro TAKE_FOLDER $Vst3Wanted $Vst3Field $Vst3Dir "$(TXT_BADVST3)"
FunctionEnd

; ---------------------------------------------------------------- uninstaller
Function un.onInit
  SetRegView 64
  !insertmacro READ_FOLDER "un." "${UNINST_KEY}" "ClapDir" $OldClapDir "${CLAP_STANDARD}"
  !insertmacro READ_FOLDER "un." "${UNINST_KEY}" "Vst3Dir" $OldVst3Dir "${VST3_STANDARD}"
FunctionEnd

Section "Uninstall"
  ; only what belongs to Bluesglow, there may be other plugins in the folders
  Delete "$OldClapDir\bluesglow.clap"
  RMDir /r "$OldVst3Dir\bluesglow.vst3"
  Delete "$INSTDIR\README.txt"
  Delete "$INSTDIR\LICENSE.txt"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
  DeleteRegKey HKLM "${UNINST_KEY}"
  ; user presets in %APPDATA%\Bluesglow are kept on purpose
SectionEnd
