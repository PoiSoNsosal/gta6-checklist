# Замена Luau-мода на C++ .asi (запускать только по команде пользователя, при закрытой игре).
$ErrorActionPreference = 'Stop'
$vodka = 'D:\Games\vodka'
$proj  = Join-Path $vodka 'checklist-cpp'
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$bk = Join-Path $vodka "checklist-dev\backup\swap-$stamp"
New-Item -ItemType Directory -Force -Path $bk | Out-Null

$luau = Join-Path $vodka 'scripts\checklist.luau'
if (Test-Path $luau) {
    Copy-Item $luau (Join-Path $bk 'checklist.luau') -Force
    Copy-Item (Join-Path $vodka 'scripts\sounds\*.wav') $bk -Force
    Rename-Item $luau 'checklist.luau.disabled' -Force
} else {
    Write-Output 'note: scripts\checklist.luau не найден (уже отключён?)'
}

Copy-Item (Join-Path $proj 'build\checklist.asi') (Join-Path $vodka 'plugins\checklist.asi') -Force
Copy-Item (Join-Path $proj 'assets\sounds\*.wav') (Join-Path $vodka 'scripts\sounds\') -Force
Write-Output ("swap done, backup: " + $bk)
Write-Output 'Запустите игру; откат: переименовать checklist.luau.disabled -> checklist.luau и удалить plugins\checklist.asi'
