@echo off
chcp 65001 >nul
rem GTA 6 Checklist - installer (runs install.ps1 next to this file)
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0install.ps1" %*
echo.
pause
