@echo off
rem save_sync: читает сейв GTA VI и отдаёт моду список изученных животных/машин.
rem Без аргументов — один проход.  --watch — следить за сейвом постоянно (Ctrl+C — выход).
setlocal
set "NODE=C:\Users\user\AppData\Local\hermes\tools\node-26.15.1-win32-x64\node.exe"
if not exist "%NODE%" set "NODE=node"
"%NODE%" "%~dp0save_sync.js" %*
if "%~1"=="" pause
