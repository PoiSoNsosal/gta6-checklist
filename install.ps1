# install.ps1 — установка мода «GTA 6 · Настоящие 100 %» (C++ .asi, плагин VISE: VODKA, VIctory-Bogdy, LarpCity и др.).
# Запуск: install.bat  (или powershell -NoProfile -ExecutionPolicy Bypass -File install.ps1)
param(
    [string]$GameDir = ''
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path

Write-Host ''
Write-Host '=== GTA 6 · Настоящие 100 % — установка (C++ .asi) ===' -ForegroundColor Cyan
Write-Host ''

if (-not $GameDir) {
    $def = 'D:\Games\vodka'
    $inp = Read-Host "Папка VODKA (где vodka.exe и папки plugins/scripts) [$def]"
    if ($inp) { $GameDir = $inp.Trim().Trim('"') } else { $GameDir = $def }
}
if (-not (Test-Path -LiteralPath $GameDir)) {
    Write-Host "Папка не найдена: $GameDir" -ForegroundColor Red
    exit 1
}
if (-not (Test-Path -LiteralPath (Join-Path $GameDir 'vise_core.dll'))) {
    Write-Host "Внимание: в $GameDir нет vise_core.dll — похоже, VISE здесь не установлен." -ForegroundColor Yellow
    Write-Host "  Мод — плагин VISE: поставьте VISE (Install-VISE.cmd из github.com/letilav0/VISE/releases) в папку раннера," -ForegroundColor Yellow
    Write-Host "  потом запустите install.bat ещё раз. Файлы всё равно скопирую." -ForegroundColor Yellow
}
if (-not (Test-Path -LiteralPath (Join-Path $GameDir 'vodka.exe')) -and -not (Test-Path -LiteralPath (Join-Path $GameDir 'vise_core.dll'))) {
    Write-Host "Внимание: ни vodka.exe, ни vise_core.dll не найдены в $GameDir — ставлю всё равно." -ForegroundColor Yellow
}

$plugins = Join-Path $GameDir 'plugins'
$scripts = Join-Path $GameDir 'scripts'
New-Item -ItemType Directory -Force -Path $plugins | Out-Null
New-Item -ItemType Directory -Force -Path $scripts | Out-Null
New-Item -ItemType Directory -Force -Path (Join-Path $scripts 'sounds') | Out-Null
New-Item -ItemType Directory -Force -Path (Join-Path $scripts 'save_sync') | Out-Null

# 1) файлы мода
Copy-Item (Join-Path $root 'plugins\checklist.asi') $plugins -Force
Copy-Item (Join-Path $root 'scripts\sounds\*.wav') (Join-Path $scripts 'sounds') -Force
Copy-Item (Join-Path $root 'scripts\save_sync\*') (Join-Path $scripts 'save_sync') -Force
Write-Host ('  checklist.asi -> ' + $plugins)
Write-Host ('  sounds/save_sync -> ' + $scripts)

# 2) старый Luau-мод отключаем, чтобы не было двойного чек-листа
$lua = Join-Path $scripts 'checklist.luau'
if (Test-Path -LiteralPath $lua) {
    Move-Item -LiteralPath $lua -Destination ($lua + '.disabled') -Force
    Write-Host '  старый scripts\checklist.luau -> checklist.luau.disabled' -ForegroundColor Yellow
}

# 3) автозапуск синхронизации с сейвом (скрыто, без окна: conhost --headless)
$run = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'
$syncWatch = Join-Path $scripts 'save_sync\sync_watch.ps1'
$syncCmd = 'conhost.exe --headless powershell.exe -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File "' + $syncWatch + '"'
Set-ItemProperty -Path $run -Name 'GTA6 Checklist Save Sync' -Value $syncCmd
Write-Host '  автозапуск прописан (HKCU Run): GTA6 Checklist Save Sync'

# 4) запустить синк сейчас (скрыто)
Start-Process conhost.exe -ArgumentList '--headless','powershell.exe','-NoProfile','-ExecutionPolicy','Bypass','-WindowStyle','Hidden','-File',$syncWatch

# 5) проверка Node.js (нужен только для синка)
$nodeFound = $false
$cmd = Get-Command node -ErrorAction SilentlyContinue
if ($cmd) { $nodeFound = $true }
foreach ($p in @((Join-Path $env:ProgramFiles 'nodejs\node.exe'), (Join-Path ${env:ProgramFiles(x86)} 'nodejs\node.exe'), (Join-Path $env:LOCALAPPDATA 'Programs\nodejs\node.exe'))) {
    if (Test-Path -LiteralPath $p) { $nodeFound = $true }
}

Write-Host ''
if ($nodeFound) {
    Write-Host '  Node.js найден — синхронизация с сейвом работает.' -ForegroundColor Green
} else {
    Write-Host '  Node.js не найден: синхронизация с сейвом работать не будет.' -ForegroundColor Yellow
    Write-Host '  Поставьте Node.js LTS с https://nodejs.org и перезапустите install.bat (мод работает и без неё).'
}
Write-Host ''
Write-Host 'Готово! Запустите игру (VODKA: vodka-launcher.exe --play; другой раннер — его лаунчером) и нажмите в игре F3.' -ForegroundColor Cyan
Write-Host 'Пока меню открыто, игра стоит на паузе; F3 или Esc — закрыть.'
Write-Host ''
