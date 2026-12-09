@echo off
setlocal

:: Usage:
::   build.bat           -> builds 64-bit DLL (default for modern AIMP on Windows 11)
::   build.bat x86       -> builds 32-bit DLL (for 32-bit AIMP)
::   build.bat x64       -> builds 64-bit DLL

set "ARCH=%~1"
if "%ARCH%"=="" set "ARCH=x64"

if /I "%ARCH%"=="x86" (
    set "CMAKE_ARCH=Win32"
    set "BUILD_DIR=build-x86"
) else if /I "%ARCH%"=="x64" (
    set "CMAKE_ARCH=x64"
    set "BUILD_DIR=build-x64"
) else (
    echo [ERROR] Unsupported architecture: "%ARCH%"
    echo Usage: build.bat [x64^|x86]
    exit /b 1
)

if not exist "sdk\apiPlugin.h" (
    echo [ERROR] AIMP SDK C++ headers not found in .\sdk\
    echo Download the AIMP SDK from https://aimp.ru/?do=download^&os=windows^&cat=sdk
    echo and copy the files from Sources\Cpp\ into the .\sdk\ folder.
    exit /b 1
)

echo Configuring (%ARCH%)...
cmake -S . -B "%BUILD_DIR%" -A %CMAKE_ARCH% -DAIMP_SDK_DIR="%CD%\sdk"
if errorlevel 1 exit /b 1

echo Building Release DLL (%ARCH%)...
cmake --build "%BUILD_DIR%" --config Release
if errorlevel 1 exit /b 1

echo.
echo [SUCCESS] Plugin built at: %BUILD_DIR%\Release\aimp_audio_switcher.dll
echo Copy aimp_audio_switcher.dll into:
echo   %%APPDATA%%\AIMP\Plugins\aimp_audio_switcher\aimp_audio_switcher.dll
echo (or your AIMP installation's Plugins\aimp_audio_switcher\ folder)
endlocal
