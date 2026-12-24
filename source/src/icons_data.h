// Сгенерировано gen/gen_icons.py. НЕ РЕДАКТИРОВАТЬ.
#pragma once
struct CDIconDef { const char* name; const unsigned char* rgba; int w, h; };
extern const CDIconDef CD_ICONS[];
extern const int CD_ICONS_N;
extern const unsigned char ICON_ATLAS[];   // RGBA8, CD_ATLAS_W x CD_ATLAS_H (сетка CD_ATLAS_COLS)
extern const int CD_ATLAS_W;
extern const int CD_ATLAS_H;
extern const int CD_ATLAS_CELL;            // клетка атласа (48 + 2*2 поля)
extern const int CD_ATLAS_COLS;            // число клеток в строке атласа (остальное — следующие строки)
