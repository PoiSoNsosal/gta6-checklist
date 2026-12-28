#!/usr/bin/env bash
# Сборка checklist.asi (MinGW-w64 GCC 16, D:\Tools\mingw64)
set -e
GXX="D:/Tools/mingw64/mingw64/bin/g++.exe"
INC="D:/GTA6mod/checklist-dev/vise-sdk/VISE-Offline-Luau-0.1.0-windows-x64/include"
ROOT="$(dirname "$0")/.."
cd "$ROOT"
mkdir -p build
"$GXX" -std=c++20 -O2 -shared -static \
  -I "$INC" -I src \
  src/checklist_data.cpp src/icons_data.cpp src/photos.cpp src/photos_index.cpp src/core.cpp src/ui.cpp src/entry.cpp \
  -o build/checklist.asi -lwinmm -lwinhttp -lshell32 \
  "$@"
ls -la build/checklist.asi
