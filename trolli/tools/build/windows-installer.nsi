; Trolli Slicer: installer for Windows. Needs no administrator, installs for the user who starts it.
;   makensis /DVERSION=0.5.3 /DSOURCE=<program folder> /DLIST=<list.nsh> /DOUTPUT=<setup.exe> windows-installer.nsi
; <list.nsh> comes from windows-installer-list.py and names the files and folders at the top of the program folder.
;
; Parameters: /S = without a window, /D=<folder> (last, without quotes) = where to,
;             /UPDATE = started by the program itself: waits for it to end, shows only the progress, starts it again.
Unicode true
!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "FileFunc.nsh"
!include "x64.nsh"
!include "WinVer.nsh"

!define APP "Trolli Slicer"
!define EXE "Trolli Slicer.exe"
!define MARK "installed.txt"
!define PAGE_URL "https://github.com/DerTrolli/Trolli-Slicer"
!define UNINST "Software\Microsoft\Windows\CurrentVersion\Uninstall\${APP}"
!define KEY "Software\${APP}"
!include "${LIST}" ; macros REMOVE_PROGRAM and INSTALL_SIZE

Name "${APP} ${VERSION}"
OutFile "${OUTPUT}"
RequestExecutionLevel user
InstallDir "$LOCALAPPDATA\Programs\${APP}"
InstallDirRegKey HKCU "${KEY}" "InstallDir"
SetCompressor /SOLID lzma
SetCompressorDictSize 64
BrandingText "${APP} ${VERSION}"
VIProductVersion "${VERSION}.0"
VIAddVersionKey "ProductName" "${APP}"
VIAddVersionKey "FileDescription" "${APP} Setup"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "ProductVersion" "${VERSION}"
VIAddVersionKey "LegalCopyright" "GNU AGPL 3, based on Snapmaker Orca and OrcaSlicer"

!define MUI_ICON "${ICON}"
!define MUI_UNICON "${ICON}"
!define MUI_ABORTWARNING

Var Update

!define MUI_PAGE_CUSTOMFUNCTION_PRE SkipInUpdate
!insertmacro MUI_PAGE_WELCOME
!define MUI_PAGE_CUSTOMFUNCTION_PRE SkipInUpdate
!insertmacro MUI_PAGE_LICENSE "${SOURCE}\LICENSE.txt"
!define MUI_PAGE_CUSTOMFUNCTION_PRE SkipInUpdate
!define MUI_PAGE_CUSTOMFUNCTION_LEAVE CheckFolder
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!define MUI_PAGE_CUSTOMFUNCTION_PRE SkipInUpdate
!define MUI_FINISHPAGE_RUN "$INSTDIR\${EXE}"
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

; The first one is used for all other languages.
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "German"
LangString OPEN ${LANG_ENGLISH} "${APP} is still open. Please close it, then click Retry."
LangString OPEN ${LANG_GERMAN} "${APP} ist noch geöffnet. Bitte schließen Sie das Programm und klicken Sie dann auf Wiederholen."
LangString OTHER ${LANG_ENGLISH} "This folder already contains other files. Please choose another one."
LangString OTHER ${LANG_GERMAN} "Dieser Ordner enthält schon andere Dateien. Bitte wählen Sie einen anderen."
LangString WINDOWS ${LANG_ENGLISH} "${APP} needs Windows 10 or 11, 64 bit."
LangString WINDOWS ${LANG_GERMAN} "${APP} braucht Windows 10 oder 11 mit 64 Bit."
LangString FAILED ${LANG_ENGLISH} "Not all files could be written. Please run the setup again."
LangString FAILED ${LANG_GERMAN} "Nicht alle Dateien konnten geschrieben werden. Bitte starten Sie das Setup noch einmal."
LangString SETTINGS ${LANG_ENGLISH} "Also delete your settings and your own presets?"
LangString SETTINGS ${LANG_GERMAN} "Auch Ihre Einstellungen und eigenen Profile löschen?"

Function .onInit
    ${IfNot} ${RunningX64}
    ${OrIfNot} ${AtLeastWin10}
        MessageBox MB_OK|MB_ICONSTOP "$(WINDOWS)" /SD IDOK
        SetErrorLevel 3
        Quit
    ${EndIf}
    StrCpy $Update 0
    ${GetParameters} $0
    ClearErrors
    ${GetOptions} $0 "/UPDATE" $1
    ${IfNot} ${Errors}
        StrCpy $Update 1
        SetAutoClose true
    ${EndIf}
    ${If} ${Silent}
        Call FolderIsOurs
        ${If} $0 == 0
            SetErrorLevel 4
            Quit
        ${EndIf}
    ${EndIf}
FunctionEnd

Function SkipInUpdate
    ${If} $Update == 1
        Abort
    ${EndIf}
FunctionEnd

; $0 = 1: $INSTDIR is new, empty or has an older version of this program
Function FolderIsOurs
    StrCpy $0 1
    ${If} ${FileExists} "$INSTDIR\${MARK}"
        Return
    ${EndIf}
    ${If} ${FileExists} "$INSTDIR\*.*"
        ${DirState} "$INSTDIR" $1 ; 0 = empty
        ${If} $1 == 1
            StrCpy $0 0
        ${EndIf}
    ${EndIf}
FunctionEnd

; The program always gets a folder of its own, also when somebody types "D:\".
Function CheckFolder
    ${GetFileName} "$INSTDIR" $0
    ${If} $0 != "${APP}"
        StrCpy $1 $INSTDIR 1 -1
        ${If} $1 == "\"
            StrCpy $INSTDIR $INSTDIR -1
        ${EndIf}
        StrCpy $INSTDIR "$INSTDIR\${APP}"
    ${EndIf}
    Call FolderIsOurs
    ${If} $0 == 0
        MessageBox MB_OK|MB_ICONEXCLAMATION "$(OTHER)"
        Abort
    ${EndIf}
FunctionEnd

; A running program cannot be opened for writing.
!macro WAIT_FOR_PROGRAM ID
    StrCpy $1 0
    wait_${ID}:
    ${If} ${FileExists} "$INSTDIR\${EXE}"
        ClearErrors
        FileOpen $0 "$INSTDIR\${EXE}" a
        ${If} ${Errors}
            IntOp $1 $1 + 1
            ${If} $1 < 120 ; a minute
            ${AndIf} $Update == 1
                Sleep 500
                Goto wait_${ID}
            ${EndIf}
            MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "$(OPEN)" /SD IDCANCEL IDRETRY wait_${ID}
            SetErrorLevel 5
            Quit
        ${EndIf}
        FileClose $0
    ${EndIf}
!macroend

Section
    !insertmacro WAIT_FOR_PROGRAM install
    StrCpy $2 0
    ${If} ${FileExists} "$INSTDIR\${MARK}"
        StrCpy $2 1 ; an older version
        !insertmacro REMOVE_PROGRAM
    ${EndIf}

    SetOutPath "$INSTDIR"
    ; first of all, so that a setup that was interrupted can be run again
    FileOpen $0 "$INSTDIR\${MARK}" w
    FileWrite $0 "${VERSION}$\r$\n"
    FileClose $0
    ClearErrors
    File /r "${SOURCE}\*.*"
    ${If} ${Errors}
    ${OrIfNot} ${FileExists} "$INSTDIR\${EXE}"
        MessageBox MB_OK|MB_ICONSTOP "$(FAILED)" /SD IDOK
        SetErrorLevel 6
        Quit
    ${EndIf}
    WriteUninstaller "$INSTDIR\Uninstall.exe"

    CreateShortcut "$SMPROGRAMS\${APP}.lnk" "$INSTDIR\${EXE}"
    ${If} $2 == 0 ; an update does not bring back a shortcut that was deleted
        CreateShortcut "$DESKTOP\${APP}.lnk" "$INSTDIR\${EXE}"
    ${EndIf}

    WriteRegStr HKCU "${KEY}" "InstallDir" "$INSTDIR"
    WriteRegStr HKCU "${UNINST}" "DisplayName" "${APP}"
    WriteRegStr HKCU "${UNINST}" "DisplayVersion" "${VERSION}"
    WriteRegStr HKCU "${UNINST}" "DisplayIcon" "$INSTDIR\${EXE}"
    WriteRegStr HKCU "${UNINST}" "Publisher" "DerTrolli"
    WriteRegStr HKCU "${UNINST}" "URLInfoAbout" "${PAGE_URL}"
    WriteRegStr HKCU "${UNINST}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKCU "${UNINST}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
    WriteRegStr HKCU "${UNINST}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
    WriteRegDWORD HKCU "${UNINST}" "EstimatedSize" ${INSTALL_SIZE}
    WriteRegDWORD HKCU "${UNINST}" "NoModify" 1
    WriteRegDWORD HKCU "${UNINST}" "NoRepair" 1
SectionEnd

Function .onInstSuccess
    ${If} $Update == 1
        Exec '"$INSTDIR\${EXE}"'
    ${EndIf}
FunctionEnd

Function un.onInit
    StrCpy $Update 0
FunctionEnd

; Only deletes what the setup wrote. Other files in the folder stay, and the folder with them.
Section "Uninstall"
    ${IfNot} ${FileExists} "$INSTDIR\${MARK}"
        SetErrorLevel 4
        Quit
    ${EndIf}
    !insertmacro WAIT_FOR_PROGRAM uninstall
    !insertmacro REMOVE_PROGRAM
    Delete "$INSTDIR\${MARK}"
    Delete "$INSTDIR\Uninstall.exe"
    RMDir "$INSTDIR"
    Delete "$SMPROGRAMS\${APP}.lnk"
    Delete "$DESKTOP\${APP}.lnk"
    DeleteRegKey HKCU "${UNINST}"
    DeleteRegKey HKCU "${KEY}"
    MessageBox MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2 "$(SETTINGS)" /SD IDNO IDNO keep
    RMDir /r "$APPDATA\${APP}"
    keep:
SectionEnd
