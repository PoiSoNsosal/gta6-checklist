// Сгенерировано gen/gen_map_tiles.py (подложка: GTAVIMap by Jean Ropke, imagery (c) Rockstar Games).
#pragma once
#define CD_MAP_X0   (-11200.0000f)
#define CD_MAP_Y0   (10100.0000f)
#define CD_MAP_WW   (14400.0000f)
#define CD_MAP_WH   (19200.0000f)
#define CD_MAP_TW   1024
#define CD_MAP_NLEV 4
struct CDMapLev { float upp; int cols, rows; };
static const CDMapLev CD_MAP_LEV[CD_MAP_NLEV] = {
  {4.687500f, 3, 4},   // L0
  {1.500000f, 10, 13},   // L1
  {0.750000f, 19, 25},   // L2
  {0.375000f, 38, 50},   // L3
};
