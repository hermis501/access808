@echo off
rem Quick build: the plugin and its installer, without the tests.
rem   1. Configures CMake (first run only)
rem   2. Builds the VST3 plugin (Release)
rem   3. Builds the installer with Inno Setup 6
rem Result: build\installer\Access808-<version>-Windows-Setup.exe
rem For a full build with the tests, use build-installer.bat.

setlocal
cd /d "%~dp0"

where cmake >nul 2>nul
if errorlevel 1 (
    echo ERROR: CMake was not found. Install CMake and try again.
    goto :fail
)

if not exist "C:\Program Files (x86)\Inno Setup 6\ISCC.exe" if not exist "C:\Program Files\Inno Setup 6\ISCC.exe" (
    echo ERROR: Inno Setup 6 was not found. Install it from jrsoftware.org and try again.
    goto :fail
)

if not exist "build\CMakeCache.txt" (
    echo.
    echo Step 1 of 3: configuring the project. The first time takes about two minutes.
    cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DACCESS808_BUILD_TESTS=OFF
    if errorlevel 1 (
        echo ERROR: configuring failed.
        goto :fail
    )
) else (
    echo.
    echo Step 1 of 3: project already configured.
)

echo.
echo Step 2 of 3: building the plugin.
cmake --build build --config Release --target Access808_VST3 -- -m
if errorlevel 1 (
    echo ERROR: building the plugin failed.
    goto :fail
)

echo.
echo Step 3 of 3: building the installer.
cmake --build build --config Release --target installer
if errorlevel 1 (
    echo ERROR: building the installer failed.
    goto :fail
)

echo.
echo Done. The installer is in the build\installer folder:
dir /b build\installer\*.exe
echo.
pause
exit /b 0

:fail
echo.
echo The build stopped because of the error above.
pause
exit /b 1
