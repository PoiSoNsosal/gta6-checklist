@echo off
chcp 65001 >nul
rem GTA 6 Checklist - uninstall (runs uninstall.ps1 next to this file)
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0uninstall.ps1" %*
echo.
pause
