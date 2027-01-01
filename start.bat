@echo off
setlocal
set "SCRIPT_DIR=%~dp0"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%SCRIPT_DIR%scripts\start-project.ps1" %*
if errorlevel 1 (
    echo.
    echo [ERROR] Process exited with error code %errorlevel%.
    pause
)
