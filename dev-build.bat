@echo off
rem Incremental developer build (no installer). Override QT_DIR if Qt lives elsewhere.
setlocal
if not defined QT_DIR set "QT_DIR=%USERPROFILE%\Tools\Qt\6.4.2\msvc2019_64"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -property installationPath`) do set "VS=%%i"
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set "PATH=%QT_DIR%\bin;%PATH%"
rem Leave some cores free for other work.
set "CL=/MP6"
if not exist "%~dp0build-dev" mkdir "%~dp0build-dev"
cd /d "%~dp0build-dev"
rem -r also refreshes the Makefiles of subprojects whose .pro changed
qmake -r ..\qFlipper.pro -spec win32-msvc CONFIG+=release || exit /b 1
nmake /nologo || exit /b 1
rem So that it also runs when an AI app starts it
if not exist Qt6Core.dll windeployqt --release --no-compiler-runtime --qmldir ..\application qFlipperAgent.exe >nul || exit /b 1
