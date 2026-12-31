@echo off
rem Builds the installer: build\qFlipperAgentSetup-64bit.exe. Everything it needs can be overridden:
rem   QT_DIR        Qt 6 for MSVC           NSIS          makensis.exe (nsis.sourceforge.io)
rem   SIGNING_TOOL  a program that signs the file it gets as its argument
setlocal EnableDelayedExpansion

set ARCH_BITS=64
set TARGET=qFlipperAgent
set PROJECT_DIR=%~dp0
set PROJECT_DIR=%PROJECT_DIR:~0,-1%
set BUILD_DIR=%PROJECT_DIR%\build
set DIST_DIR=%BUILD_DIR%\%TARGET%
set DEPS_DIR=%BUILD_DIR%\deps

if not defined QT_DIR set "QT_DIR=%USERPROFILE%\Tools\Qt\6.4.2\msvc2019_64"
if not exist "%QT_DIR%\bin\qmake.exe" set "QT_DIR=C:\Qt\6.4.2\msvc2019_64"
if not exist "%QT_DIR%\bin\qmake.exe" echo Could not find Qt, set QT_DIR && goto error

if not defined NSIS for %%i in ("%ProgramFiles(x86)%\NSIS\makensis.exe" "%USERPROFILE%\Tools\nsis-3.11\makensis.exe") do if exist %%i set "NSIS=%%~i"
if not defined NSIS echo Could not find NSIS, set NSIS to makensis.exe && goto error

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -property installationPath`) do set "VS=%%i"
call "%VS%\VC\Auxiliary\Build\vcvars%ARCH_BITS%.bat" >nul || goto error
set "PATH=%QT_DIR%\bin;%PATH%"
rem Leave some cores free for other work
set "CL=/MP6"

rem A fresh package every time, whatever was deleted must not stay in it
if exist "%DIST_DIR%" rmdir /S /Q "%DIST_DIR%"
if not exist "%DEPS_DIR%" mkdir "%DEPS_DIR%"
cd /d "%BUILD_DIR%" || goto error

qmake -r "%PROJECT_DIR%\qFlipper.pro" -spec win32-msvc CONFIG+=release CONFIG+=qtquickcompiler || goto error
rem nmake does not notice a new version number
for /r "%BUILD_DIR%" %%i in (application.obj applicationupdater.obj main.obj mcpserver.obj) do if exist "%%i" del "%%i"
nmake /nologo || goto error
nmake /nologo install || goto error

windeployqt --release --no-compiler-runtime --dir "%DIST_DIR%" "%DIST_DIR%\plugins\flipperproto0.dll" || goto error
windeployqt --release --no-compiler-runtime --qmldir "%PROJECT_DIR%\application" "%DIST_DIR%\%TARGET%.exe" || goto error
windeployqt --release --no-compiler-runtime "%DIST_DIR%\%TARGET%-cli.exe" || goto error

rem The driver for the Flipper's recovery mode
set DRIVER_SHA256=66a4a19b68a475211436dc4980ac9e0ce9df9f9738ce052b57e702064e9364c2
if not exist "%DEPS_DIR%\driver.zip" curl -fL -o "%DEPS_DIR%\driver.zip" https://cdn.flipperzero.one/STM32_DFU_USB_Driver.zip || goto error
certutil -hashfile "%DEPS_DIR%\driver.zip" SHA256 | findstr /i %DRIVER_SHA256% >nul || (echo The driver package has changed && goto error)
%SystemRoot%\System32\tar.exe -xf "%DEPS_DIR%\driver.zip" -C "%DIST_DIR%" || goto error

rem Next to the app, as installing them takes an administrator
for /d %%i in ("%VCToolsRedistDir%x64\Microsoft.VC*.CRT") do copy /Y "%%i\*.dll" "%DIST_DIR%" >nul || goto error
if not exist "%DIST_DIR%\vcruntime140.dll" echo Could not find the Visual C++ runtime && goto error
copy /Y "%PROJECT_DIR%\LICENSE" "%DIST_DIR%\LICENSE.txt" >nul || goto error

if defined SIGNING_TOOL (
    call "%SIGNING_TOOL%" "%DIST_DIR%\%TARGET%.exe" || goto error
    call "%SIGNING_TOOL%" "%DIST_DIR%\%TARGET%-cli.exe" || goto error
    set SIGN_FLAG="/DSIGNING_TOOL=%SIGNING_TOOL%"
)

cd /d "%PROJECT_DIR%"
"%NSIS%" /V2 /DNAME=%TARGET% /DARCH_BITS=%ARCH_BITS% %SIGN_FLAG% installer_windows.nsi || goto error
if defined SIGNING_TOOL call "%SIGNING_TOOL%" "%BUILD_DIR%\%TARGET%Setup-%ARCH_BITS%bit.exe" || goto error

rem For the install script
cd /d "%BUILD_DIR%"
powershell -NoProfile -Command "$f = '%TARGET%Setup-%ARCH_BITS%bit.exe'; $h = [BitConverter]::ToString([Security.Cryptography.SHA256]::Create().ComputeHash([IO.File]::ReadAllBytes((Resolve-Path $f)))) -replace '-'; [IO.File]::WriteAllText((Join-Path $pwd ($f + '.sha256')), $h.ToLower() + ' *' + $f + [char]10)" || goto error

echo The installer is %BUILD_DIR%\%TARGET%Setup-%ARCH_BITS%bit.exe
exit /b 0

:error
echo There were errors during the build process!
exit /b 1
