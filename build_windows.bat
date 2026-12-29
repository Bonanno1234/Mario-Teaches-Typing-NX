@echo off
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0build_windows.ps1" %*
if errorlevel 1 (
    echo Build failed!
    pause
    exit /b 1
)
echo.
pause
