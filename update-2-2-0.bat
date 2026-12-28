@echo off
chcp 65001 >nul
rem GTA 6 Checklist - update from any previous version to 2.2.0 (runs update.ps1 next to this file)
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0update.ps1" %*
echo.
pause
