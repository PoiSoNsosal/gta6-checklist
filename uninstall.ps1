# uninstall.ps1 — удаление мода «GTA 6 · Настоящие 100 %» (плагин VISE .asi, фото, карта, звуки, save_sync, автозапуск).
# Запуск: uninstall.bat  (или powershell -NoProfile -ExecutionPolicy Bypass -File uninstall.ps1 [-GameDir <папка>] [-Yes] [-RemoveData] [-NoService])
# По умолчанию сохранённый прогресс и настройки (scripts\.data\checklist_cpp.state, checklist_theme.ini, mapmarks.json) НЕ удаляются.
param(
    [string]$GameDir = '',
    [switch]$Yes,
    [switch]$RemoveData,
    [switch]$NoService
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path

try {
    . (Join-Path $root 'checklist-install-lib.ps1')

    Write-Host ''
    Write-Host '=== GTA 6 · Настоящие 100 % — удаление мода ===' -ForegroundColor Cyan
    Write-Host ''

    $GameDir = Resolve-ModGameDir $GameDir 'Папка раннера (где его .exe и папки plugins/scripts)'

    if (-not (Test-Path -LiteralPath (Join-Path $GameDir 'scripts'))) {
        Write-Host ("В $GameDir нет папки scripts — похоже, мод здесь не устанавливался.") -ForegroundColor Yellow
        exit 0
    }

    if (-not (Test-ModFileWritable (Join-Path $GameDir 'plugins\checklist.asi'))) {
        Write-Host 'Файл plugins\checklist.asi занят — похоже, игра запущена. Закройте игру и повторите удаление.' -ForegroundColor Red
        exit 1
    }

    if (-not $Yes) {
        $ans = Read-Host ("Удалить мод «Настоящие 100 %» из " + $GameDir + "? [y/N]")
        if ($ans -notmatch '^\s*(y|yes|д|да)\s*$') {
            Write-Host 'Отменено.'
            exit 0
        }
    }

    $deleteData = [bool]$RemoveData
    if (-not $Yes -and -not $RemoveData) {
        $ans2 = Read-Host 'Удалить также сохранённый прогресс и настройки мода (scripts\.data\checklist_*)? [y/N]'
        if ($ans2 -match '^\s*(y|yes|д|да)\s*$') { $deleteData = $true }
    }

    $stopped = 0
    if (-not $NoService) { $stopped = Stop-ModWatcher $GameDir }

    $removed = @()

    $asi = Join-Path $GameDir 'plugins\checklist.asi'
    if (Test-Path -LiteralPath $asi) {
        Remove-Item -LiteralPath $asi -Force
        $removed += 'plugins\checklist.asi'
    }

    $scripts = Join-Path $GameDir 'scripts'
    $soundsDir = Join-Path $scripts 'sounds'
    $removedSounds = 0
    foreach ($name in $script:ModSoundNames) {
        $p = Join-Path $soundsDir $name
        if (Test-Path -LiteralPath $p) {
            Remove-Item -LiteralPath $p -Force
            $removedSounds++
        }
    }
    if ($removedSounds -gt 0) { $removed += ("scripts\sounds (" + $removedSounds + " wav)") }
    if ((Test-Path -LiteralPath $soundsDir) -and -not (Get-ChildItem -LiteralPath $soundsDir -Force -ErrorAction SilentlyContinue)) {
        Remove-Item -LiteralPath $soundsDir -Force
    }

    foreach ($dname in @('checklist_photos', 'checklist_map', 'save_sync')) {
        $p = Join-Path $scripts $dname
        if (Test-Path -LiteralPath $p) {
            Remove-Item -LiteralPath $p -Recurse -Force
            $removed += ('scripts\' + $dname)
        }
    }

    $runRemoved = $false
    $inboxRemoved = $false
    if (-not $NoService) {
        $runRemoved = Remove-ModAutostart $GameDir
        $inboxRemoved = Remove-ModSyncInbox
    }

    $dataRemoved = 0
    if ($deleteData) { $dataRemoved = Remove-ModUserData $GameDir }

    Write-Host ''
    if ($removed.Count -eq 0 -and -not $runRemoved) {
        Write-Host 'Мод не найден — возможно, он уже удалён. Остатки автозапуска проверены.' -ForegroundColor Yellow
    } else {
        Write-Host 'Удалено:' -ForegroundColor Green
        foreach ($x in $removed) { Write-Host ('  ' + $x) }
        if ($stopped -gt 0) { Write-Host ("  остановлен watcher синка: " + $stopped + " проц.") }
        if ($runRemoved) { Write-Host '  автозапуск синхронизации (HKCU Run): GTA6 Checklist Save Sync' }
        if ($inboxRemoved) { Write-Host '  %LOCALAPPDATA%\VISE\custom_menu_cmd.json (SYNC1)' }
    }

    $luaDisabled = Join-Path $scripts 'checklist.luau.disabled'
    if (Test-Path -LiteralPath $luaDisabled) {
        Write-Host '  scripts\checklist.luau.disabled (бэкап старого Luau-мода) оставлен — удалите вручную, если не нужен.' -ForegroundColor Yellow
    }

    if ($deleteData) {
        Write-Host ("  данные мода в scripts\.data: удалено " + $dataRemoved + " эл.")
    } else {
        $state = Join-Path $scripts '.data\checklist_cpp.state'
        if (Test-Path -LiteralPath $state) {
            Write-Host '  Прогресс и настройки мода в scripts\.data сохранены (удалить можно вручную или с -RemoveData).' -ForegroundColor Yellow
        }
    }

    Write-Host ''
    Write-Host 'Готово! Мод удалён.' -ForegroundColor Cyan
    Write-Host ''
} catch {
    Write-Host ''
    Write-Host ("Ошибка: " + $_.Exception.Message) -ForegroundColor Red
    exit 1
}
