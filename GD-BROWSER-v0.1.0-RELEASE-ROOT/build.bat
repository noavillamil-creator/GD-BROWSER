@echo off
setlocal
cd /d "%~dp0"

echo.
echo  ======================================================
echo   GD BROWSER v0.1.0 - WEBVIEW2 EDITOR BROWSER
echo  ======================================================
echo.

where geode >nul 2>nul
if errorlevel 1 (
    echo [ERROR] Geode CLI was not found in PATH.
    echo Install/configure Geode CLI, then run this file again.
    pause
    exit /b 1
)

where cmake >nul 2>nul
if errorlevel 1 (
    echo [ERROR] CMake was not found in PATH.
    echo Install CMake 3.29 or newer and retry.
    pause
    exit /b 1
)

echo [1/2] Geode will configure the project.
echo       On the first build, CMake downloads Microsoft's WebView2 C++ SDK.
echo       This requires internet access.
echo.
echo [2/2] Building GD Browser...
geode build
if errorlevel 1 (
    echo.
    echo [BUILD FAILED] Scroll up for the first CMake or compiler error.
    pause
    exit /b 1
)

echo.
echo [SUCCESS] GD Browser build finished.
echo Look in the Geode build output for the .geode package.
echo.
pause
endlocal
