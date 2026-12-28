#!/usr/bin/env bash
# Сборка и запуск смоук-теста UI (фейковый draw-API, без игры)
set -e
GXX="D:/Tools/mingw64/mingw64/bin/g++.exe"
INC="D:/GTA6mod/checklist-dev/vise-sdk/VISE-Offline-Luau-0.1.0-windows-x64/include"
ROOT="$(dirname "$0")/.."
cd "$ROOT"
mkdir -p build
"$GXX" -std=c++20 -O1 -static -I "$INC" -I src \
  tests/test_ui_smoke.cpp src/checklist_data.cpp src/icons_data.cpp src/photos.cpp src/photos_index.cpp src/core.cpp src/ui.cpp \
  -o build/test_ui_smoke.exe -lwinmm -lwinhttp -lshell32
./build/test_ui_smoke.exe
