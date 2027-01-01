@echo off
setlocal
set "SCRIPT_DIR=%~dp0"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%SCRIPT_DIR%scripts\install-dependencies.ps1" %*
if errorlevel 1 (
    echo.
    echo [ERROR] Dependency setup encountered an error.
    pause
)
