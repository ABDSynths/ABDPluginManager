@echo off
setlocal enabledelayedexpansion
cd /d "%~dp0"

if /i "%1"=="clean" (
    if exist build rmdir /s /q build
    if exist WebUI\dist rmdir /s /q WebUI\dist
    exit /b 0
)

echo [1/3] Building WebUI...
call node scripts/build_webui.mjs
if errorlevel 1 exit /b 1

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VS_ARG="
if exist "%VSWHERE%" (
    for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
        set "VS_ARG=-DCMAKE_GENERATOR_INSTANCE=%%i"
    )
)

echo [2/3] Configuring CMake...
cmake -B build -S . -DCMAKE_BUILD_TYPE=Release "%VS_ARG%"
if errorlevel 1 exit /b 1

echo [3/3] Building Release...
cmake --build build --config Release --parallel
if errorlevel 1 exit /b 1

if /i "%1"=="test" (
    ctest --test-dir build -C Release --output-on-failure
    if errorlevel 1 exit /b 1
)

echo [OK] Build complete: build\Release\ABDPluginManager.exe
