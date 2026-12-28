# Исходники — GTA 6 · Настоящие 100 % (C++ .asi, v2.2.0)

Плагин VISE (C++20, C ABI 1.11, SDK VISE 1.2.0) — `plugins/checklist.asi`.
В архиве для пользователя исходников нет: `source/` лежит только в репозитории.

## Файлы

```
src/
  app.h               общие объявления (MOD_VERSION, TABS_N=10, MAP_TAB=11, SETTINGS_TAB=12, состояние, тосты)
  core.cpp            ядро: состояние (.state v2, миграция v1), blob v8 в сохранении, автоотметки,
                      синк SYNC1, сверка с сейвом, GPS, тосты
  ui.cpp              отрисовка на draw-API VISE (register_hud): 12 вкладок (10 списков + «Карта» +
                      «Настройки»), фильтры, поиск, карточки с фото, карта (тайлы, метки, фильтры),
                      скроллбар, тосты, настройки (уведомления, палитры, язык, синк, обновления, JSON)
  photos.cpp/.h       декодер stb_image, canvas-кэш фото (LRU ≤ 8, при открытой карте ≤ 2)
  photos_index.*      СГЕНЕРИРОВАНО (gen_photos.py): id → файл фото
  map_data.h          СГЕНЕРИРОВАНО (gen_map_tiles.py): уровни/размеры пирамиды тайлов
  entry.cpp           VISE_PLUGIN_ENTRY/SHUTDOWN: register_tick / register_hud / register_key / события
  checklist_data.*    СГЕНЕРИРОВАНО (gen_cpp_data.py): 8781 пункт в 10 вкладках, 429 суб-бит, группы,
                      ключи оружия/одежды, коллектаблы, discoverables, дубли одежды (CD_DUPMAP)
  icons_data.*        СГЕНЕРИРОВАНО (gen_icons.py): иконки 48×48 RGBA + атлас ICON_ATLAS + 22 значка карты
  stb_image.h         декодер JPEG (public domain / MIT)
gen/
  build.sh            сборка (MinGW-w64 GCC 16, VISE SDK 1.2.0)
  gen_cpp_data.py     Luau-база → src/checklist_data.cpp/.h (вкладки 8/9/10 разделены)
  gen_icons.py        PIL-генератор иконок → assets/icons/*.png + src/icons_data.cpp
  gen_photos.py       фото 480 px (JPEG q85) → assets/photos/<id>.jpg + src/photos_index.cpp
  gen_map_tiles.py    PMTiles GTAVIMap → assets/map/map_L<k>_<c>_<r>.jpg + src/map_data.h
  gvmap.py, pmtiles.py — чтение PMTiles/геопривязка GTAVIMap
  gen_challenge_map.py — challenge_map.json (80 челленджей из сейва)
  gen_sounds.py       синтез WAV → assets/sounds/*.wav
  gen_docs_images.py, gen_docs_gallery.py — баннер/иконка/16:9-галерея для PortWatch
  dupes_map.json      {скрытый id: оставшийся id} — дубли одежды
  en_translations.json, translate_base.py — английские переводы карточек
  swap_to_cpp.ps1     старый скрипт замены Luau-мода (для 2.2.0 используйте install/update из архива)
assets/               icons/ и sounds/ — в снимке; photos/ и map/ генерируются скриптами (в репозитории)
tests/
  test_ui_smoke.cpp   смоук-тест UI/логики без игры (фейковый draw-API)
  build_smoke.sh      сборка и запуск теста
```

## Сборка

Нужны: MinGW-w64 GCC 16 (UCRT, posix-seh; проверялось на WinLibs 16.2.0), VISE SDK 1.2.0
(`include/vise.hpp`, `vise_builtins.hpp`, `vise_gameui_api_v1` — header-only, ABI 1.11).

В `gen/build.sh` поправьте пути `GXX` (g++.exe) и `INC` (папка `include` из SDK), затем:

```
bash gen/build.sh
```

Флаги: `-std=c++20 -O2 -shared -static` (обязательно `-static`, иначе тянется libwinpthread-1.dll
и плагин не грузится), `-lwinmm` (PlaySound), `-lwinhttp` (проверка обновлений), `-lshell32` (ссылки).

Офлайн-проверка (SDK 1.2.0): `vise-sdk-host.exe <путь к checklist.asi>` →
`cpp port initialized (tick=1, hud=0, key=1)`, `ready: v2.2.0 — 8269 visible items (8781 total, 512 dupes merged)
in 10 tabs, 429 sub-bits`, `act: init rule set (20 rules)`, `cpp port shutdown`.

Смоук-тест: `bash tests/build_smoke.sh` — все 12 вкладок, фото (натуральные пропорции, 630/630 машин),
карта (лимит 16 canvas'ов VISE, ≤ 1 тайл за кадр), поиск, экспорт/импорт JSON, EN-режим.

## Генерация данных

`gen_cpp_data.py` читает Luau-базу из `D:\Games\vodka\checklist-dev\master\lib` (модули
`checklist_db_*.luau`; в релиз не входят — это исходная база чек-листа) и пишет
`src/checklist_data.cpp/.h`. `gen/dupes_map.json` — карта склеенных дублей одежды.

## Совместимость

- VISE 1.2.0+ (ABI 1.11), GTA VI 1.0.2.1 (Xbox-билд), любой VISE-раннер (VODKA, VIctory-Bogdy, LarpCity и др.).
- Blob `GTA6 Checklist` v8: 8781 бит пунктов + 429 суб-бит — совместим с Luau-версией 1.x.
- Файл состояния `scripts\.data\checklist_cpp.state`: v2 (10 вкладок + карта/настройки); старый v1
  мигрирует при загрузке (вкладка 9→10, 10→11, 11→12; группы `grp.9`→10, `t_*` из `grp.8`→9).
- Скрытые дубли: флаг `0x80` в `CDItem::flags`, `CD_DUPMAP` (hidden → keep);
  прогресс и автоотметка по хешу гардероба переносятся на оставшийся пункт.
