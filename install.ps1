# install.ps1 — установка мода «GTA 6 · Настоящие 100 %» (C++ .asi, плагин VISE: VODKA, VIctory-Bogdy, LarpCity и др.).
# Запуск: install.bat  (или powershell -NoProfile -ExecutionPolicy Bypass -File install.ps1 [-GameDir <папка>] [-NoService])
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
    Write-Host ("=== GTA 6 · Настоящие 100 % — установка v$ver (C++ .asi) ===") -ForegroundColor Cyan
    Write-Host ''

    $GameDir = Resolve-ModGameDir $GameDir 'Папка раннера (где его .exe и папки plugins/scripts)'

    if (-not (Test-Path -LiteralPath (Join-Path $GameDir 'vise_core.dll'))) {
        Write-Host ("Внимание: в $GameDir нет vise_core.dll — похоже, VISE здесь не установлен.") -ForegroundColor Yellow
        Write-Host '  Мод — плагин VISE: поставьте VISE 1.2.0+ (Install-VISE.cmd из github.com/letilav0/VISE/releases) в папку раннера,' -ForegroundColor Yellow
        Write-Host '  потом запустите install.bat ещё раз (или update-2-2-0.bat). Файлы всё равно скопирую.' -ForegroundColor Yellow
    }
    Write-ModViseWarning $GameDir

    if (-not (Test-ModFileWritable (Join-Path $GameDir 'plugins\checklist.asi'))) {
        Write-Host 'Файл plugins\checklist.asi занят — похоже, игра запущена. Закройте игру и повторите установку.' -ForegroundColor Red
        exit 1
    }

    $bak = Backup-ModData $GameDir $ver
    if ($bak.Path) { Write-Host ("  бэкап: " + $bak.Path) }

    if (-not $NoService) { [void](Stop-ModWatcher $GameDir) }

    $r = Copy-ModToGame $root $GameDir
    if ($r.LuauDisabled) {
        Write-Host '  старый scripts\checklist.luau -> checklist.luau.disabled' -ForegroundColor Yellow
    }

    if (-not $NoService) {
        Save-ModGameDir $GameDir
        [void](Set-ModAutostart $GameDir)
        [void](Start-ModWatcher $GameDir)
        Write-Host '  автозапуск синхронизации прописан (HKCU Run): GTA6 Checklist Save Sync'
    }

    Write-Host ''
    Write-ModNodeStatus
    Write-Host ''
    Write-Host ("Готово! Установлен мод v$ver. Запустите игру (VODKA: vodka-launcher.exe --play; другой раннер — его лаунчером) и нажмите в игре F3.") -ForegroundColor Cyan
    Write-Host 'Пока меню открыто, игра стоит на паузе; F3 или Esc — закрыть.'
    Write-Host 'Для обновления потом запускайте update-<версия>.bat, для удаления — uninstall.bat.'
    Write-Host ''
} catch {
    Write-Host ''
    Write-Host ("Ошибка: " + $_.Exception.Message) -ForegroundColor Red
    exit 1
}
