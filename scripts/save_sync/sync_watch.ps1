# sync_watch.ps1 — запускает save_sync.js --watch (автозапуск, окно скрыто: -WindowStyle Hidden).
# Сам сторожит node: если save_sync.js упал/завершился — перезапускает через 5 с.
# Ищет node.exe: переменная GTA6_SYNC_NODE, PATH, стандартные места, hermes tools.
$ErrorActionPreference = 'SilentlyContinue'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$log = Join-Path $here 'sync_watch.log'
function Write-SyncLog([string]$m) {
    try { Add-Content -Path $log -Value ((Get-Date -Format 'yyyy-MM-dd HH:mm:ss') + ' ' + $m) } catch { }
}

$cands = @()
if ($env:GTA6_SYNC_NODE) { $cands += $env:GTA6_SYNC_NODE }
$cmd = Get-Command node -ErrorAction SilentlyContinue
if ($cmd) { $cands += $cmd.Source }
$cands += @(
    (Join-Path $env:ProgramFiles 'nodejs\node.exe'),
    (Join-Path ${env:ProgramFiles(x86)} 'nodejs\node.exe'),
    (Join-Path $env:LOCALAPPDATA 'Programs\nodejs\node.exe'),
    (Join-Path $env:USERPROFILE 'AppData\Local\hermes\tools\node-*\node.exe')
)
$node = $null
foreach ($p in $cands) {
    if (-not $p) { continue }
    $item = Get-Item $p -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($item) { $node = $item.FullName; break }
}
if (-not $node) { Write-SyncLog 'node.exe не найден — сохранение-синк выключен (поставьте Node.js LTS)'; exit 0 }

$script = Join-Path $here 'save_sync.js'
Write-SyncLog ("start: " + $node)

while ($true) {
    # один экземпляр: если save_sync.js уже крутится (другой вотчер) — выходим
    $already = Get-CimInstance Win32_Process -Filter "Name = 'node.exe'" | Where-Object { $_.CommandLine -like '*save_sync.js*' }
    if ($already) { Write-SyncLog 'save_sync.js уже запущен — выходим'; break }

    & $node $script --watch *>> $log
    Write-SyncLog ("node завершился (код " + $LASTEXITCODE + "), перезапуск через 5 с")
    Start-Sleep -Seconds 5
}
Write-SyncLog 'exit'
