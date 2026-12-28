# update.ps1 — обновление мода «GTA 6 · Настоящие 100 %» с ЛЮБОЙ предыдущей версии до версии из архива.
# Запуск: update-2-2-0.bat  (или powershell -NoProfile -ExecutionPolicy Bypass -File update.ps1 [-GameDir <папка>] [-NoService])
# Сохраняет прогресс/настройки (scripts\.data), делает бэкап старого плагина и данных в scripts\.data\backup-before-*.
param(
    [string]$GameDir = '',
    [switch]$NoService
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path

try {
    . (Join-Path $root 'checklist-install-lib.ps1')
    $ver = Get-ModVersion $root

    Write-Host ''
    Write-Host ("=== GTA 6 · Настоящие 100 % — обновление до v$ver (C++ .asi) ===") -ForegroundColor Cyan
    Write-Host ''

    $GameDir = Resolve-ModGameDir $GameDir 'Папка раннера (где его .exe и папки plugins/scripts)'

    if (-not (Test-Path -LiteralPath (Join-Path $GameDir 'vise_core.dll'))) {
        Write-Host ("Внимание: в $GameDir нет vise_core.dll — похоже, VISE здесь не установлен.") -ForegroundColor Yellow
        Write-Host '  Мод — плагин VISE 1.2.0+: поставьте VISE, потом запустите update-2-2-0.bat ещё раз. Файлы всё равно скопирую.' -ForegroundColor Yellow
    }
    Write-ModViseWarning $GameDir

    # Плагин загружается в процесс игры и занят, пока она запущена: не трогаем файлы и не убиваем игру.
    if (-not (Test-ModFileWritable (Join-Path $GameDir 'plugins\checklist.asi'))) {
        Write-Host 'Файл plugins\checklist.asi занят — похоже, игра запущена.' -ForegroundColor Red
        Write-Host 'Сохранитесь, закройте игру и запустите update-2-2-0.bat ещё раз.' -ForegroundColor Red
        exit 1
    }

    $bak = Backup-ModData $GameDir $ver
    if ($bak.Path) {
        Write-Host ("  бэкап старой версии: " + $bak.Path + " (файлов: " + $bak.Items + ")")
    } else {
        Write-Host '  старая версия не найдена — будет чистая установка (прогресс сохранится, если он есть).'
    }

    if (-not $NoService) {
        $stopped = Stop-ModWatcher $GameDir
        if ($stopped -gt 0) { Write-Host ("  остановлен watcher синка: " + $stopped + " проц.") }
    }

    $r = Copy-ModToGame $root $GameDir
    if ($r.LuauDisabled) {
        Write-Host '  старый scripts\checklist.luau -> checklist.luau.disabled' -ForegroundColor Yellow
    }

    if (-not $NoService) {
        Save-ModGameDir $GameDir
        [void](Set-ModAutostart $GameDir)
        [void](Start-ModWatcher $GameDir)
        Write-Host '  автозапуск синхронизации обновлён и перезапущен (HKCU Run): GTA6 Checklist Save Sync'
    }

    Write-Host ''
    Write-ModNodeStatus
    Write-Host ''
    Write-Host ("Готово! Мод обновлён до v$ver (с любой предыдущей версии).") -ForegroundColor Cyan
    Write-Host 'Прогресс и настройки сохранены; старый .state v1 мигрирует автоматически при первом запуске.'
    Write-Host 'Запустите игру и нажмите F3 (плагин загружается только при старте игры).'
    Write-Host ''
} catch {
    Write-Host ''
    Write-Host ("Ошибка: " + $_.Exception.Message) -ForegroundColor Red
    exit 1
}
