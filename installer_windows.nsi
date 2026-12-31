; qFlipper Windows Installer Build Script 
; requires NullSoft Installer 3.08 or later
; Reference http://kkmalar.org/WebApplication/qz-print-2.0.0-RC1/ant/windows/windows-packager.nsi.in


;--------------------------------
;Include Modern UI

  !include "MUI2.nsh"

;--------------------------------
;General

  Unicode true
  
  ;Compression algorithm used to compress files/data in the installer
  SetCompressor /solid /final lzma

  !define /ifndef NAME "qFlipperAgent" ; Files and registry, so that it can live next to qFlipper
  !define /ifndef TITLE "qFlipper Agent"
  !define /ifndef COMPANY "qFlipper Agent contributors"
  !define /ifndef ARCH_BITS 64
  !define UNINSTALL_EXE "$INSTDIR\uninstall.exe"
  !define UNINSTALL_REG_PATH "Software\Microsoft\Windows\CurrentVersion\Uninstall\${NAME}"
  !define STM32_DRIVER_PATH "$INSTDIR\STM32 Driver"

  ; Include File Functions Header
  !include "FileFunc.nsh"

  ; Include macros to handle installations on x64 machines
  !include "x64.nsh"

  ; Logic operators lib for calculating DPI
  !include 'LogicLib.nsh'

  ; Detect Windows Version lib
  !include 'WinVer.nsh'

  Name "${TITLE}"
  OutFile "build\${NAME}Setup-${ARCH_BITS}bit.exe"

  ; Get version tag from git. Will be used in titles
  !tempfile StdOut
  !echo "${StdOut}"
  !system '"git" describe --tags --abbrev=0 --exclude "*-rc*" > "${StdOut}"'
  !define /file VERSION "${StdOut}"
  !delfile "${StdOut}"
  !undef StdOut

  ; Only for this user. This needs no administrator, so Windows does not ask about an unknown publisher.
  RequestExecutionLevel user
  InstallDir "$LOCALAPPDATA\Programs\${NAME}"

  ; Installer/Uninstaller Icon
  !define MUI_ICON "installer-assets\icons\${NAME}-installer.ico"
  !define MUI_UNICON "installer-assets\icons\${NAME}-uninstaller.ico"

  ; Enable scaling for high DPI screen
  ManifestDPIAware true

  ; Sign the Uninstaller.exe file
  !ifdef SIGNING_TOOL
    !uninstfinalize '"${SIGNING_TOOL}" "%1"'
  !endif

  ; Version Information displayer in Properties -> Details tab
  ; Required for antivirus databases
  VIProductVersion "${VERSION}.0" ; Only exact 4 numbers allowed x.x.x.x
  VIAddVersionKey "FileDescription" "${TITLE} Windows Installer"
  VIAddVersionKey "FileVersion" "${VERSION}.0"
  VIAddVersionKey "ProductName" "${TITLE}"
  VIAddVersionKey "ProductVersion" "${VERSION}.0"
  VIAddVersionKey "CompanyName" "${COMPANY}"
  VIAddVersionKey "LegalCopyright" "(C) Flipper Devices Inc. and contributors, GPLv3"

;--------------------------------
;Installer wizard pages

  ; Global window title 
  Caption "${TITLE} ${VERSION} Setup"

  !define MUI_HEADERIMAGE
  !define MUI_HEADERIMAGE_BITMAP "installer-assets\backgrounds\windows_installer\windows_installer_header216.bmp"
  !define MUI_HEADERIMAGE_UNBITMAP "installer-assets\backgrounds\windows_installer\windows_installer_header216.bmp"

  ; Welcome and Finish page settings
  !define MUI_WELCOMEPAGE_TITLE  "Welcome to ${TITLE} ${VERSION} Setup"
  !define MUI_WELCOMEPAGE_TEXT "${TITLE} does everything qFlipper does, and lets you tell your Flipper Zero what to do in plain words, with your own AI.$\r$\n$\r$\n$\r$\n$\r$\n$\r$\n$\r$\n$\r$\n$\r$\nCredits$\r$\nCode:   Georgii Surkov$\r$\nDesign: Valerie Aquamine, Dmitry Pavlov$\n$\r$\nOpen Source and Distributed under GPL v3 License$\r$\nCopyright (C) 2022 Flipper Devices Inc."
  !define MUI_WELCOMEFINISHPAGE_BITMAP "installer-assets\backgrounds\windows_installer\windows_installer_welcome216.bmp"
  !define MUI_UNWELCOMEFINISHPAGE_BITMAP "installer-assets\backgrounds\windows_uninstaller\windows_uninstaller_welcome216.bmp"
  !define MUI_PAGE_CUSTOMFUNCTION_SHOW showHiDpi ; HiDpi replace image hack for welcome page
  !insertmacro MUI_PAGE_WELCOME

  !insertmacro MUI_PAGE_DIRECTORY 
  !insertmacro MUI_PAGE_COMPONENTS
  ;!define MUI_FINISHPAGE_NOAUTOCLOSE ; Debug
  !insertmacro MUI_PAGE_INSTFILES

  !define MUI_FINISHPAGE_TITLE "${TITLE} ${VERSION} Setup Complete"
  !define MUI_FINISHPAGE_RUN "$INSTDIR\${NAME}.exe"
  !define MUI_FINISHPAGE_RUN_TEXT "Run ${TITLE} now"
  ; The "readme" checkbox is the only other one that this page has
  !define MUI_FINISHPAGE_SHOWREADME
  !define MUI_FINISHPAGE_SHOWREADME_TEXT "Add icon to desktop"
  !define MUI_FINISHPAGE_SHOWREADME_FUNCTION addDesktopIcon
  !define MUI_FINISHPAGE_LINK "More Info --> Flipper Zero Documentation"
  !define MUI_FINISHPAGE_LINK_LOCATION "https://docs.flipperzero.one"
  !define MUI_PAGE_CUSTOMFUNCTION_SHOW showHiDpi ; HiDpi replace image hack for finish page
  !insertmacro MUI_PAGE_FINISH

  !insertmacro MUI_UNPAGE_WELCOME
  !insertmacro MUI_UNPAGE_CONFIRM
  !insertmacro MUI_UNPAGE_COMPONENTS
  !define MUI_UNFINISHPAGE_NOAUTOCLOSE ; do not close uninstall log
  !insertmacro MUI_UNPAGE_INSTFILES
  !insertmacro MUI_UNPAGE_FINISH

;--------------------------------
; Languages

  !insertmacro MUI_LANGUAGE "English"

;--------------------------------
; Helpers

  !macro StopApp
    DetailPrint "Looking for a running ${NAME}.exe..."
    ; Also ends the copies that AI apps started
    nsExec::ExecToLog 'taskkill.exe /F /IM ${NAME}.exe'
    Pop $0
    Sleep 500
  !macroend

  Function addDesktopIcon
    CreateShortCut "$DESKTOP\${TITLE}.lnk" "$INSTDIR\${NAME}.exe"
  FunctionEnd

;--------------------------------
;Installer Sections

Section "-Main Application"

    ; Only ever empty a folder that is ours: somebody may have picked one with other things in it
    ${IfNot} ${FileExists} "$INSTDIR\${NAME}.exe"
      ${DirState} "$INSTDIR" $0
      ${If} $0 == 1
        StrCpy $INSTDIR "$INSTDIR\${NAME}"
      ${EndIf}
    ${EndIf}

    ; Use 64bit registry keys, not WOW6432Node
    SetRegView 64 

    ; Up to 2.3.1 it was installed for all users, which takes an administrator to remove
    ReadRegStr $R1 HKLM "Software\${NAME}" ""
    ${If} $R1 != ""
    ${AndIf} ${FileExists} "$R1\uninstall.exe"
      DetailPrint "Removing the older version from $R1..."
      ClearErrors
      ExecShellWait "runas" "$R1\uninstall.exe" "/S"
      ${If} ${Errors}
        MessageBox MB_OK|MB_ICONSTOP "The older version has to be removed first. Start this again and answer Yes, or remove it in Windows Settings, Apps." /SD IDOK
        Abort
      ${EndIf}
      ; It goes on in a copy of itself
      ${For} $0 1 120
        ${IfNot} ${FileExists} "$R1\${NAME}.exe"
          ${Break}
        ${EndIf}
        Sleep 500
      ${Next}
    ${EndIf}

    !insertmacro StopApp

    ${If} ${FileExists} "$INSTDIR\${NAME}.exe"
      RMDir /r "$INSTDIR"
    ${EndIf}

	SetOutPath $INSTDIR

    ; Extract files
    SetOverwrite on
    File /r "build\${NAME}\*"
    

    WriteUninstaller "${UNINSTALL_EXE}"

    WriteRegStr HKCU "Software\${NAME}" "" $INSTDIR ; Save real install path for next update
    WriteRegStr HKCU "${UNINSTALL_REG_PATH}" "DisplayName" "${TITLE} ${VERSION}"
    WriteRegStr HKCU "${UNINSTALL_REG_PATH}" "Publisher" "${COMPANY}"
    WriteRegStr HKCU "${UNINSTALL_REG_PATH}" "UninstallString" "$\"${UNINSTALL_EXE}$\""
    WriteRegStr HKCU "${UNINSTALL_REG_PATH}" "QuietUninstallString" "$\"${UNINSTALL_EXE}$\" /S"
    WriteRegStr HKCU "${UNINSTALL_REG_PATH}" "DisplayIcon" "$\"$INSTDIR\${NAME}.exe$\""
    WriteRegStr HKCU "${UNINSTALL_REG_PATH}" "DisplayVersion" "${VERSION}"
    WriteRegDWORD HKCU "${UNINSTALL_REG_PATH}" "NoModify" 1
    WriteRegDWORD HKCU "${UNINSTALL_REG_PATH}" "NoRepair" 1
SectionEnd

Section "USB DFU Driver" UsbDriverSection
  ${DisableX64FSRedirection}
  ${If} ${FileExists} "$SYSDIR\DriverStore\FileRepository\stm32bootloader.inf_amd64_*"
    DetailPrint "The STM32 DFU driver is already there"
  ${Else}
    ; Windows asks for this program of its own. Everything but repairing a Flipper works without the driver.
    DetailPrint "Installing STM32 DFU Driver..."
    ExecShellWait "runas" "$SYSDIR\pnputil.exe" '/add-driver "${STM32_DRIVER_PATH}\STM32Bootloader.inf" /install' SW_HIDE
  ${EndIf}
SectionEnd

Section "Start menu entry" StartMenuSection
	CreateShortCut "$SMPROGRAMS\${TITLE}.lnk" "$INSTDIR\${NAME}.exe"
SectionEnd

; The last page asks, which the install script does not show
Section "-Desktop icon"
  ${If} ${Silent}
    Call addDesktopIcon
  ${EndIf}
SectionEnd

Section "-Cleanup"

    ; Use 64bit registry keys, not WOW6432Node
    SetRegView 64 

	;RMDir /r "${STM32_DRIVER_PATH}"

	${GetSize} "$INSTDIR" "/S=0K" $0 $1 $2
	IntFmt $0 "0x%08X" $0
	WriteRegDWORD HKCU "${UNINSTALL_REG_PATH}" "EstimatedSize" "$0"
SectionEnd


; Section to remove all Flipper Drivers, unchecked by default
Section /o "un.Remove Drivers" RemoveDriversSection
  DetailPrint "Removing drivers. This may take a while..."
  ExecShellWait "runas" "$SYSDIR\WindowsPowerShell\v1.0\powershell.exe" '-ExecutionPolicy RemoteSigned -File "${STM32_DRIVER_PATH}\delete_all_dfu_drivers.ps1"'
SectionEnd

;--------------------------------
;Uninstaller Section

Section "un.Uninstall ${TITLE}" UninstallqFlipperSection

  ; Use 64bit registry keys, not WOW6432Node
  SetRegView 64 

  !insertmacro StopApp

  ; Take the app out of the AI apps it was connected to
  nsExec::ExecToLog '"$INSTDIR\${NAME}.exe" --disconnect-agents'

  Delete "$DESKTOP\${TITLE}.lnk"
  Delete "$SMPROGRAMS\${TITLE}.lnk"
  Delete "$INSTDIR\uninstall.exe"
  DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\${NAME}"
  DeleteRegKey HKCU "Software\${NAME}"
  RMDir /r "$INSTDIR"
SectionEnd


;--------------------------------
; Descriptions
; A text hovers over a component on choosing components to install on MUI_PAGE_COMPONENTS
   
  ;Language strings
  LangString DESC_UsbDriverSection ${LANG_ENGLISH} "For repairing a Flipper in recovery mode. Windows asks for permission."
  LangString DESC_StartMenuSection ${LANG_ENGLISH} "Add ${TITLE} to Windows Start menu"
  LangString DESC_RemoveDriversSection ${LANG_ENGLISH} "Remove all STM32 USB drivers from the system"
  LangString DESC_UninstallqFlipperSection ${LANG_ENGLISH} "Remove ${TITLE} from this computer"
  ;Assign language strings to install sections
  !insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
    !insertmacro MUI_DESCRIPTION_TEXT ${UsbDriverSection} $(DESC_UsbDriverSection)
    !insertmacro MUI_DESCRIPTION_TEXT ${StartMenuSection} $(DESC_StartMenuSection)
  !insertmacro MUI_FUNCTION_DESCRIPTION_END
  ;Assign language strings to UNinstall sections
  !insertmacro MUI_UNFUNCTION_DESCRIPTION_BEGIN
    !insertmacro MUI_DESCRIPTION_TEXT ${RemoveDriversSection} $(DESC_RemoveDriversSection)
  !insertmacro MUI_UNFUNCTION_DESCRIPTION_END


;-------------------------------
; Function runs on every installer exe start

  Function .onInit

    ; Abort if not Windows 10 and newer
    ${IfNot} ${AtLeastWin10}
      MessageBox MB_OK|MB_ICONSTOP "Can not install ${TITLE}. Windows 10 and newer required"
      Abort
    ${EndIf}

    ${If} ${RunningX64}
      ${DisableX64FSRedirection} ; Disable using SysWOW64 for 32-bit files
      SetRegView 64 ; Use 64bit registry keys, not WOW6432Node
    ${Else}
      MessageBox MB_OK|MB_ICONSTOP "Error: Can't install ${TITLE} on 32-bit Windows. Use 64-bit version of Windows"
      Abort ; Exit installer if 32 bit windows
     ${EndIf}  

    ; Get install dir from Registry
    ReadRegStr $R0 HKCU "Software\${NAME}" ""
    ; Set $INSTDIR only if registry value not empty
    ${If} $R0 != ""  
      StrCpy $INSTDIR $R0
    ${EndIf}

    ; Enable install log, need NSIS special build https://nsis.sourceforge.io/Special_Builds
    ;LogSet on ;  Debug


    ;-------------------------------
    ; Initialize images files for HiDpi hack on every installer start
    ; Refers to https://gist.github.com/sredna/c294cdf9014e03d8cd6f8bd4a39437ec
    ; http://forums.winamp.com/showthread.php?t=443754

    InitPluginsDir
    ; Installer Welcome images
    File /oname=$PLUGINSDIR\windows_installer_welcome96.bmp installer-assets\backgrounds\windows_installer\windows_installer_welcome96.bmp
    File /oname=$PLUGINSDIR\windows_installer_welcome120.bmp installer-assets\backgrounds\windows_installer\windows_installer_welcome120.bmp
    File /oname=$PLUGINSDIR\windows_installer_welcome144.bmp installer-assets\backgrounds\windows_installer\windows_installer_welcome144.bmp
    File /oname=$PLUGINSDIR\windows_installer_welcome168.bmp installer-assets\backgrounds\windows_installer\windows_installer_welcome168.bmp
    File /oname=$PLUGINSDIR\windows_installer_welcome192.bmp installer-assets\backgrounds\windows_installer\windows_installer_welcome192.bmp
    File /oname=$PLUGINSDIR\windows_installer_welcome216.bmp installer-assets\backgrounds\windows_installer\windows_installer_welcome216.bmp

    ; Installer Finish images 
    File /oname=$PLUGINSDIR\windows_installer_finish96.bmp installer-assets\backgrounds\windows_installer\windows_installer_finish96.bmp
    File /oname=$PLUGINSDIR\windows_installer_finish120.bmp installer-assets\backgrounds\windows_installer\windows_installer_finish120.bmp
    File /oname=$PLUGINSDIR\windows_installer_finish144.bmp installer-assets\backgrounds\windows_installer\windows_installer_finish144.bmp
    File /oname=$PLUGINSDIR\windows_installer_finish168.bmp installer-assets\backgrounds\windows_installer\windows_installer_finish168.bmp
    File /oname=$PLUGINSDIR\windows_installer_finish192.bmp installer-assets\backgrounds\windows_installer\windows_installer_finish192.bmp
    File /oname=$PLUGINSDIR\windows_installer_finish216.bmp installer-assets\backgrounds\windows_installer\windows_installer_finish216.bmp

    ; Installer/Uninstaller header
    File /oname=$PLUGINSDIR\windows_installer_header96.bmp installer-assets\backgrounds\windows_installer\windows_installer_header96.bmp
    File /oname=$PLUGINSDIR\windows_installer_header120.bmp installer-assets\backgrounds\windows_installer\windows_installer_header120.bmp
    File /oname=$PLUGINSDIR\windows_installer_header144.bmp installer-assets\backgrounds\windows_installer\windows_installer_header144.bmp
    File /oname=$PLUGINSDIR\windows_installer_header168.bmp installer-assets\backgrounds\windows_installer\windows_installer_header168.bmp
    File /oname=$PLUGINSDIR\windows_installer_header192.bmp installer-assets\backgrounds\windows_installer\windows_installer_header192.bmp
    File /oname=$PLUGINSDIR\windows_installer_header216.bmp installer-assets\backgrounds\windows_installer\windows_installer_header216.bmp
  FunctionEnd

;-------------------------------
; Function runs on every UNinstaller exe start
Function un.onInit
    ${If} ${RunningX64}
      ${DisableX64FSRedirection} ; Disable using SysWOW64 for 32-bit files
      SetRegView 64 ; Use 64bit registry keys, not WOW6432Node
    ${EndIf}
FunctionEnd

;-------------------------------
; Function for dirty hijack image depends on DPI
  Function showHiDpi
    System::Call USER32::GetDpiForSystem()i.r0 
    ${If} $0 U<= 0 
        System::Call USER32::GetDC(i0)i.r1 
        System::Call GDI32::GetDeviceCaps(ir1,i88)i.r0 
        System::Call USER32::ReleaseDC(i0,ir1) 
    ${EndIf} 
    
    ; If DPI greater than 216, do nothing and use default image and scaling
    ${If} $0 <= 216
      ${NSD_SetImage} $mui.WelcomePage.Image $PLUGINSDIR\windows_installer_welcome$0.bmp $mui.WelcomePage.Image.Bitmap
      ${NSD_SetImage} $mui.FinishPage.Image $PLUGINSDIR\windows_installer_finish$0.bmp $mui.FinishPage.Image.Bitmap
      SetBrandingImage /IMGID=1046 "$PLUGINSDIR\windows_installer_header$0.bmp"
    ${EndIf}
  FunctionEnd 

