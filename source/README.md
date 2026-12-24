# Исходники — GTA 6 · Настоящие 100 % (C++ .asi)

Плагин VISE (C++20, C ABI 1.10) — `plugins/checklist.asi`.

## Файлы

```
src/
  app.h               общие объявления (состояние, тосты, UI state)
  core.cpp            ядро: состояние, .state-файл, blob v8 в сохранении, автоотметки, синк SYNC1,
                      сверка с сейвом, GPS, тосты
  ui.cpp              отрисовка на draw-API VISE (register_hud): полноэкранное меню, звёздный фон,
                      вкладки, фильтры, поиск, карточки, скроллбар, тосты, вкладка «Настройки»
                      (уведомления, палитры, язык, синк, ссылки, обновления, экспорт/импорт JSON)
  entry.cpp           VISE_PLUGIN_ENTRY/SHUTDOWN: register_tick / register_hud / register_key / события
  checklist_data.cpp  СГЕНЕРИРОВАНО (gen_cpp_data.py): 8781 пункт, 429 суб-бит, группы, вкладки,
                      ключи оружия/одежды, коллектаблы, discoverables, дубли одежды (CD_DUPMAP)
  icons_data.cpp      СГЕНЕРИРОВАНО (gen_icons.py): 23 иконки 48×48 RGBA + атлас ICON_ATLAS (один canvas)
gen/
  gen_cpp_data.py     Luau-база (checklist-dev/master/lib/*.luau) → src/checklist_data.cpp/.h
  gen_icons.py        PIL-генератор иконок → assets/icons/*.png (+ _atlas.png) + src/icons_data.cpp
  gen_sounds.py       синтез WAV → assets/sounds/*.wav
  dupes_map.json      {скрытый id: оставшийся id} — дубли одежды (gen_dupes.py в checklist-dev/build)
  build.sh            сборка (MinGW-w64 GCC 16)
  swap_to_cpp.ps1     скрипт замены Luau-мода на .asi
assets/               иконки (png, _sheet.png, _atlas.png) и звуки (wav)
tests/
  test_ui_smoke.cpp   смоук-тест UI/логики без игры (фейковый draw-API)
  build_smoke.sh      сборка и запуск теста (ui.cpp с -DClipCursor=TestClipCursorNoop)
```

## Сборка

Нужны: MinGW-w64 GCC 16 (UCRT, posix-seh; проверялось на WinLibs 16.2.0), VISE Developer SDK
(`include/vise.hpp`, `vise_builtins.hpp`, `vise_gameui_api_v1` — header-only).

В `gen/build.sh` поправьте пути `GXX` (g++.exe) и `INC` (папка `include` из SDK), затем:

```
bash gen/build.sh
```

Флаги: `-std=c++20 -O2 -shared -static` (обязательно `-static`, иначе тянется libwinpthread-1.dll
и плагин не грузится), `-lwinmm` (PlaySound), `-lwinhttp` (проверка обновлений), `-lshell32` (ссылки).

Офлайн-проверка (SDK): `vise-sdk-host.exe <путь к checklist.asi>` →
`cpp port initialized (tick=1, hud=0, key=1)`, `ready: v2.1.0 — 8269 visible items (8781 total, 512 dupes merged)
in 9 tabs, 429 sub-bits`, `act: init rule set (20 rules)`, `cpp port shutdown`.

Смоук-тест: `bash tests/build_smoke.sh` — прогон всех 11 вкладок (вкл. «Настройки»), поиска,
экспорта/импорта JSON (в подменённый `USERPROFILE`) и живого запроса к api.github.com.

## Генерация данных

`gen_cpp_data.py` читает Luau-базу из `D:\Games\vodka\checklist-dev\master\lib` (модули
`checklist_db_*.luau`; в релиз не входят — это исходная база чек-листа) и пишет
`src/checklist_data.cpp/.h` (~5.9 МБ). `gen/dupes_map.json` — карта склеенных дублей одежды.

## Совместимость

- VISE 0.9.0+, GTA VI 1.0.2.1 (Xbox-билд), VODKA / larp.
- Blob `GTA6 Checklist` v8: 8781 бит пунктов + 429 суб-бит — совместим с Luau-версией 1.x.
- Скрытые дубли: флаг `0x80` в `CDItem::flags`, `CD_DUPMAP` (hidden → keep);
  прогресс и автоотметка по хешу гардероба переносятся на оставшийся пункт.
