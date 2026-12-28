# checklist-install-lib.ps1 — общие функции для install.ps1 / update.ps1 / uninstall.ps1.
# Подключается через dot-source из скриптов рядом с этим файлом.

$script:ModRunKey = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'
$script:ModRunName = 'GTA6 Checklist Save Sync'
$script:ModSettingsKey = 'HKCU:\Software\GTA6Checklist'
$script:ModSoundNames = @('check.wav', 'uncheck.wav', 'click.wav', 'tab.wav', 'open.wav', 'close.wav', 'found.wav', 'warn.wav', 'gps.wav')
$script:ModDataFiles = @('checklist_cpp.state', 'checklist_cpp.state.bak', 'checklist_theme.ini', 'mapmarks.json')

function Get-ModVersion([string]$Root) {
    $ch = Join-Path $Root 'CHANGELOG.md'
    if (Test-Path -LiteralPath $ch) {
        $m = Select-String -LiteralPath $ch -Pattern '^##\s+(\d+\.\d+\.\d+)' | Select-Object -First 1
        if ($m -and $m.Matches.Count -gt 0) { return $m.Matches[0].Groups[1].Value }
    }
    return '2.2.0'
}

function Test-ModGameDir([string]$Dir) {
    if (-not $Dir) { return $false }
    if (-not (Test-Path -LiteralPath $Dir)) { return $false }
    if (-not (Test-Path -LiteralPath (Join-Path $Dir 'plugins'))) { return $false }
    if (-not (Test-Path -LiteralPath (Join-Path $Dir 'scripts'))) { return $false }
    return $true
}

function Get-SavedModGameDir {
    try {
        $item = Get-ItemProperty -Path $script:ModSettingsKey -Name 'GameDir' -ErrorAction Stop
        if ($item -and $item.GameDir) { return [string]$item.GameDir }
    } catch { }
    return ''
}

function Find-ModDefaultGameDir {
    $saved = Get-SavedModGameDir
    if ($saved -and (Test-ModGameDir $saved)) { return $saved }
    $cands = @()
    if ($env:VODKA_DIR) { $cands += [string]$env:VODKA_DIR }
    $cands += @('D:\Games\vodka-continued', 'D:\Games\vodka', 'C:\Games\vodka', 'D:\Games\LarpMoreBetter-0.8.1\bin')
    foreach ($c in $cands) {
        if (-not (Test-ModGameDir $c)) { continue }
        if ((Test-Path -LiteralPath (Join-Path $c 'vise_core.dll')) -or (Test-Path -LiteralPath (Join-Path $c 'plugins\checklist.asi'))) { return $c }
    }
    return 'D:\Games\vodka'
}

function Format-ModGameDir([string]$Dir) {
    $d = ''
    if ($Dir) { $d = $Dir.Trim().Trim('"').Trim() }
    if (-not $d) { return '' }
    try { $d = (Resolve-Path -LiteralPath $d -ErrorAction Stop).Path } catch { }
    return $d.TrimEnd('\')
}

function Resolve-ModGameDir([string]$GameDir, [string]$Prompt) {
    if ($GameDir) {
        $d0 = Format-ModGameDir $GameDir
        if (-not $d0 -or -not (Test-Path -LiteralPath $d0)) { throw ("Папка не найдена: " + $GameDir) }
        return $d0
    }
    $def = Find-ModDefaultGameDir
    while ($true) {
        $inp = Read-Host ($Prompt + " [$def]")
        if ($inp) { $d = Format-ModGameDir ($inp.Trim().Trim('"')) } else { $d = $def }
        if ($d -and (Test-Path -LiteralPath $d)) { return $d }
        Write-Host ("Папка не найдена: " + $d) -ForegroundColor Red
    }
}

function Save-ModGameDir([string]$Dir) {
    try {
        if (-not (Test-Path -Path $script:ModSettingsKey)) { New-Item -Path $script:ModSettingsKey -Force | Out-Null }
        Set-ItemProperty -Path $script:ModSettingsKey -Name 'GameDir' -Value $Dir
    } catch { }
}

function Get-ModViseVersion([string]$GameDir) {
    $f = Join-Path $GameDir 'vise-bundle.json'
    if (Test-Path -LiteralPath $f) {
        try {
            $j = Get-Content -LiteralPath $f -Raw -Encoding UTF8 | ConvertFrom-Json
            if ($j -and $j.version) { return [string]$j.version }
        } catch { }
    }
    return ''
}

function Test-ModViseVersionOk([string]$Ver) {
    if (-not $Ver) { return $false }
    try {
        $v = [version]($Ver -replace '[^0-9\.].*$', '')
        return ($v -ge [version]'1.2.0')
    } catch { return $false }
}

function Write-ModViseWarning([string]$GameDir) {
    $vv = Get-ModViseVersion $GameDir
    if (-not $vv) {
        Write-Host 'Внимание: не найден vise-bundle.json — не удалось определить версию VISE.' -ForegroundColor Yellow
        Write-Host '  Моду 2.2.0 нужен VISE 1.2.0+ (ABI 1.11).' -ForegroundColor Yellow
        return
    }
    if (-not (Test-ModViseVersionOk $vv)) {
        Write-Host ("Внимание: установлен VISE $vv, а моду 2.2.0 нужен VISE 1.2.0+ (ABI 1.11).") -ForegroundColor Yellow
        Write-Host '  Обновите VISE (Install-VISE.cmd из github.com/letilav0/VISE/releases), иначе плагин не загрузится.' -ForegroundColor Yellow
    }
}

function Test-ModFileWritable([string]$Path) {
    if (-not (Test-Path -LiteralPath $Path)) { return $true }
    $fs = $null
    try {
        $fs = [System.IO.File]::Open($Path, [System.IO.FileMode]::Open, [System.IO.FileAccess]::ReadWrite, [System.IO.FileShare]::None)
        return $true
    } catch {
        return $false
    } finally {
        if ($fs) { $fs.Close() }
    }
}

function Get-ModSyncPath([string]$GameDir) {
    return (Join-Path (Join-Path $GameDir 'scripts') 'save_sync')
}

# Останавливает только watcher/синк ЭТОГО раннера (не трогает чужие node.exe).
function Stop-ModWatcher([string]$GameDir) {
    $syncDir = Get-ModSyncPath $GameDir
    $watchScript = (Join-Path $syncDir 'sync_watch.ps1').ToLowerInvariant()
    $syncJs = (Join-Path $syncDir 'save_sync.js').ToLowerInvariant()
    $stopped = 0
    $procs = @(Get-CimInstance Win32_Process -Filter "Name = 'node.exe' OR Name = 'powershell.exe'" -ErrorAction SilentlyContinue)
    foreach ($p in $procs) {
        $cl = [string]$p.CommandLine
        if (-not $cl) { continue }
        $low = $cl.ToLowerInvariant()
        $name = ([string]$p.Name).ToLowerInvariant()
        $match = $false
        if ($name -eq 'node.exe' -and $low.Contains($syncJs)) { $match = $true }
        if ($name -eq 'powershell.exe' -and $low.Contains($watchScript)) { $match = $true }
        if ($match) {
            try {
                Stop-Process -Id ([int]$p.ProcessId) -Force -ErrorAction Stop
                $stopped++
            } catch { }
        }
    }
    if ($stopped -gt 0) { Start-Sleep -Milliseconds 500 }
    return $stopped
}

function Get-ModAutostartCommand([string]$GameDir) {
    $watch = Join-Path (Get-ModSyncPath $GameDir) 'sync_watch.ps1'
    return ('conhost.exe --headless powershell.exe -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File "' + $watch + '"')
}

function Set-ModAutostart([string]$GameDir) {
    $val = Get-ModAutostartCommand $GameDir
    Set-ItemProperty -Path $script:ModRunKey -Name $script:ModRunName -Value $val
    return $val
}

function Remove-ModAutostart([string]$GameDir) {
    $item = Get-ItemProperty -Path $script:ModRunKey -ErrorAction SilentlyContinue
    if (-not $item) { return $false }
    $prop = $item.PSObject.Properties[$script:ModRunName]
    if (-not $prop) { return $false }
    $cur = [string]$prop.Value
    $needle = (Join-Path (Get-ModSyncPath $GameDir) 'sync_watch.ps1').ToLowerInvariant()
    if ($cur.ToLowerInvariant().Contains($needle)) {
        Remove-ItemProperty -Path $script:ModRunKey -Name $script:ModRunName -ErrorAction SilentlyContinue
        return $true
    }
    return $false
}

function Start-ModWatcher([string]$GameDir) {
    $watch = Join-Path (Get-ModSyncPath $GameDir) 'sync_watch.ps1'
    if (-not (Test-Path -LiteralPath $watch)) { return $false }
    $arg = '--headless powershell.exe -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File "' + $watch + '"'
    Start-Process -FilePath 'conhost.exe' -ArgumentList $arg
    return $true
}

function Test-ModNode {
    if (Get-Command node -ErrorAction SilentlyContinue) { return $true }
    $cands = @()
    if ($env:ProgramFiles) { $cands += (Join-Path $env:ProgramFiles 'nodejs\node.exe') }
    $pf86 = [Environment]::GetEnvironmentVariable('ProgramFiles(x86)')
    if ($pf86) { $cands += (Join-Path $pf86 'nodejs\node.exe') }
    if ($env:LOCALAPPDATA) {
        $cands += (Join-Path $env:LOCALAPPDATA 'Programs\nodejs\node.exe')
        # как в sync_watch.ps1: node из hermes tools (если есть)
        foreach ($it in @(Get-Item (Join-Path $env:LOCALAPPDATA 'hermes\tools\node-*\node.exe') -ErrorAction SilentlyContinue)) {
            if ($it) { return $true }
        }
    }
    foreach ($p in $cands) {
        if ($p -and (Test-Path -LiteralPath $p)) { return $true }
    }
    return $false
}

function Write-ModNodeStatus {
    if (Test-ModNode) {
        Write-Host '  Node.js найден — синхронизация с сейвом работает.' -ForegroundColor Green
    } else {
        Write-Host '  Node.js не найден: синхронизация с сейвом работать не будет.' -ForegroundColor Yellow
        Write-Host '  Поставьте Node.js LTS с https://nodejs.org и перезапустите установку/обновление (мод работает и без неё).'
    }
}

function Copy-ModFileIfChanged([string]$Src, [string]$Dst) {
    $copy = $true
    if (Test-Path -LiteralPath $Dst) {
        $fiS = Get-Item -LiteralPath $Src
        $fiD = Get-Item -LiteralPath $Dst
        if ($fiS.Length -eq $fiD.Length -and $fiS.LastWriteTimeUtc -eq $fiD.LastWriteTimeUtc) { $copy = $false }
    }
    if ($copy) {
        [System.IO.File]::Copy($Src, $Dst, $true)
        return $true
    }
    return $false
}

# Бэкап старого плагина и пользовательских файлов scripts\.data (если им есть что бэкапить).
function Backup-ModData([string]$GameDir, [string]$Version) {
    $dataDir = Join-Path $GameDir 'scripts\.data'
    $toCopy = @()
    $asi = Join-Path $GameDir 'plugins\checklist.asi'
    if (Test-Path -LiteralPath $asi) {
        $toCopy += [pscustomobject]@{ Name = 'checklist.asi'; FullName = $asi }
    }
    if (Test-Path -LiteralPath $dataDir) {
        foreach ($f in @(Get-ChildItem -LiteralPath $dataDir -File -ErrorAction SilentlyContinue)) {
            $toCopy += [pscustomobject]@{ Name = $f.Name; FullName = $f.FullName }
        }
    }
    if ($toCopy.Count -eq 0) { return [pscustomobject]@{ Path = ''; Items = 0 } }
    New-Item -ItemType Directory -Force -Path $dataDir | Out-Null
    $stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
    $bak = Join-Path $dataDir ('backup-before-' + $Version + '-' + $stamp)
    New-Item -ItemType Directory -Force -Path $bak | Out-Null
    foreach ($f in $toCopy) {
        Copy-Item -LiteralPath $f.FullName -Destination (Join-Path $bak $f.Name) -Force
    }
    return [pscustomobject]@{ Path = $bak; Items = $toCopy.Count }
}

# Точная синхронизация папки JPEG: копируем новые/изменённые, удаляем устаревшие .jpg.
function Sync-ModJpgFolder([string]$Src, [string]$Dst) {
    if (-not (Test-Path -LiteralPath $Src)) { throw ("В архиве нет папки: " + $Src) }
    New-Item -ItemType Directory -Force -Path $Dst | Out-Null
    $srcFiles = @(Get-ChildItem -LiteralPath $Src -File | Where-Object { $_.Extension -ieq '.jpg' })
    $names = @{}
    $copied = 0
    foreach ($f in $srcFiles) {
        $names[$f.Name.ToLowerInvariant()] = $true
        $target = Join-Path $Dst $f.Name
        if (Copy-ModFileIfChanged $f.FullName $target) { $copied++ }
    }
    $removed = 0
    $dstFiles = @(Get-ChildItem -LiteralPath $Dst -File | Where-Object { $_.Extension -ieq '.jpg' })
    foreach ($f in $dstFiles) {
        if (-not $names.ContainsKey($f.Name.ToLowerInvariant())) {
            Remove-Item -LiteralPath $f.FullName -Force
            $removed++
        }
    }
    return [pscustomobject]@{ Copied = $copied; Removed = $removed; Total = $srcFiles.Count }
}

function Copy-ModDirFiles([string]$Src, [string]$Dst) {
    if (-not (Test-Path -LiteralPath $Src)) { throw ("В архиве нет папки: " + $Src) }
    New-Item -ItemType Directory -Force -Path $Dst | Out-Null
    $copied = 0
    foreach ($f in @(Get-ChildItem -LiteralPath $Src -File)) {
        if (Copy-ModFileIfChanged $f.FullName (Join-Path $Dst $f.Name)) { $copied++ }
    }
    return $copied
}

function Copy-ModToGame([string]$Root, [string]$GameDir) {
    $srcPlugin = Join-Path $Root 'plugins\checklist.asi'
    $srcPhotos = Join-Path $Root 'scripts\checklist_photos'
    $srcMap = Join-Path $Root 'scripts\checklist_map'
    $srcSounds = Join-Path $Root 'scripts\sounds'
    $srcSync = Join-Path $Root 'scripts\save_sync'
    foreach ($p in @($srcPlugin, $srcPhotos, $srcMap, $srcSounds, $srcSync)) {
        if (-not (Test-Path -LiteralPath $p)) { throw ("В архиве не найден обязательный элемент: " + $p) }
    }
    $plugins = Join-Path $GameDir 'plugins'
    $scripts = Join-Path $GameDir 'scripts'
    $soundsDir = Join-Path $scripts 'sounds'
    $syncDir = Join-Path $scripts 'save_sync'
    foreach ($d in @($plugins, $scripts, $soundsDir, $syncDir, (Join-Path $scripts 'checklist_photos'), (Join-Path $scripts 'checklist_map'))) {
        New-Item -ItemType Directory -Force -Path $d | Out-Null
    }

    Write-Host ("  checklist.asi -> " + $plugins)
    Copy-Item -LiteralPath $srcPlugin -Destination (Join-Path $plugins 'checklist.asi') -Force

    $sounds = 0
    foreach ($f in @(Get-ChildItem -LiteralPath $srcSounds -File | Where-Object { $_.Extension -ieq '.wav' })) {
        Copy-Item -LiteralPath $f.FullName -Destination (Join-Path $soundsDir $f.Name) -Force
        $sounds++
    }
    $sync = Copy-ModDirFiles $srcSync $syncDir
    Write-Host ("  sounds: {0} wav, save_sync: {1} обновлено" -f $sounds, $sync)

    Write-Host '  фото: синхронизация...'
    $photos = Sync-ModJpgFolder $srcPhotos (Join-Path $scripts 'checklist_photos')
    Write-Host ("    фото: всего {0}, скопировано {1}, устаревших удалено {2}" -f $photos.Total, $photos.Copied, $photos.Removed)
    Write-Host '  карта: синхронизация...'
    $map = Sync-ModJpgFolder $srcMap (Join-Path $scripts 'checklist_map')
    Write-Host ("    карта: всего {0}, скопировано {1}, устаревших удалено {2}" -f $map.Total, $map.Copied, $map.Removed)

    # Старый Luau-мод отключаем, чтобы не было двойного чек-листа.
    $luauDisabled = $false
    $lua = Join-Path $scripts 'checklist.luau'
    if (Test-Path -LiteralPath $lua) {
        Move-Item -LiteralPath $lua -Destination ($lua + '.disabled') -Force
        $luauDisabled = $true
    }

    return [pscustomobject]@{
        Sounds = $sounds; SaveSync = $sync; Photos = $photos; Map = $map; LuauDisabled = $luauDisabled
    }
}

function Remove-ModUserData([string]$GameDir) {
    $dataDir = Join-Path $GameDir 'scripts\.data'
    if (-not (Test-Path -LiteralPath $dataDir)) { return 0 }
    $removed = 0
    foreach ($name in $script:ModDataFiles) {
        $p = Join-Path $dataDir $name
        if (Test-Path -LiteralPath $p) {
            Remove-Item -LiteralPath $p -Force
            $removed++
        }
    }
    foreach ($d in @(Get-ChildItem -LiteralPath $dataDir -Directory -ErrorAction SilentlyContinue)) {
        if ($d.Name -like 'backup-before-*') {
            Remove-Item -LiteralPath $d.FullName -Recurse -Force
            $removed++
        }
    }
    return $removed
}

function Remove-ModSyncInbox {
    $p = Join-Path $env:LOCALAPPDATA 'VISE\custom_menu_cmd.json'
    if (-not (Test-Path -LiteralPath $p)) { return $false }
    try {
        $txt = [System.IO.File]::ReadAllText($p)
        if ($txt.TrimStart().StartsWith('SYNC1|')) {
            Remove-Item -LiteralPath $p -Force
            return $true
        }
    } catch { }
    return $false
}
