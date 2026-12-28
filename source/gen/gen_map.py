# -*- coding: utf-8 -*-
"""Генератор подложки карты для вкладки «Карта» (GTAVIMap day, PMTiles GTAVIMap by Jean Ropke).

Вход:  gen/gvmap_z13.png + gen/gvmap_z13.json {x0, y0, z} (соседние тайлы 256px)
       px_мир = (raw_x + 15872) / (6 * 2^(z-12)), py_мир = (13312 - raw_y) / (6 * 2^(z-12))
Выход: assets/map/map_<col>_<row>.jpg   (3 x 4 тайла по 1024x1024)
       src/map_data.h                    (CD_MAP_*)
"""
import json
import os
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
OUT = os.path.join(ROOT, "assets", "map")

# Мир (сырые координаты игры), который кладём на подложку
X0, Y0 = -11200.0, 10100.0        # левый верхний угол (Y вниз = убывание raw_y)
UPP = 4.6875                      # units per pixel (3072 px на 14400 юнитов)
TW, TH = 1024, 1024
TX, TY = 3, 4                     # сетка 3072 x 4096 px
W_PX, H_PX = TX * TW, TY * TH
Z = 13
PX_PER_UNIT_AT_Z = 256.0 * (2 ** Z) / 360.0 / (1 / 0.00034332275390625)   # не используем


def src_px(x, y, x0, y0, z):
    """Мир (raw) -> пиксель склеенного z-изображения.

    Из bh() GTAVIMap: на z=10 px = 130048 + (x+15872)/24, py = 130048 + (13312-y)/24.
    """
    f = 2.0 ** (z - 10)
    k = 24.0 / f
    gx = (x + 15872.0) / k + 130048.0 * f - x0 * 256.0
    gy = (13312.0 - y) / k + 130048.0 * f - y0 * 256.0
    return gx, gy


def main():
    z = Z
    zp = os.path.join(HERE, "gvmap_z%d.png" % z)
    jp = os.path.join(HERE, "gvmap_z%d.json" % z)
    if not os.path.isfile(zp):
        print("нет", zp); sys.exit(1)
    meta = json.load(open(jp)) if os.path.isfile(jp) else {"x0": 4064, "y0": 4064, "z": z}
    img = Image.open(zp).convert("RGB")
    os.makedirs(OUT, exist_ok=True)
    for f in os.listdir(OUT):
        if f.endswith(".jpg"):
            os.remove(os.path.join(OUT, f))
    # итоговый кроп мира
    src_x0, src_y0 = src_px(X0, Y0, meta["x0"], meta["y0"], z)              # левый верхний
    src_x1, src_y1 = src_px(X0 + W_PX * UPP, Y0 - H_PX * UPP, meta["x0"], meta["y0"], z)
    box = (int(round(src_x0)), int(round(src_y0)), int(round(src_x1)), int(round(src_y1)))
    print("crop box", box, "src", img.size)
    crop = img.crop(box).resize((W_PX, H_PX), Image.LANCZOS)
    for r in range(TY):
        for c in range(TX):
            t = crop.crop((c * TW, r * TH, (c + 1) * TW, (r + 1) * TH))
            t.save(os.path.join(OUT, "map_%d_%d.jpg" % (c, r)), "JPEG", quality=84, optimize=True)
    with open(os.path.join(ROOT, "src", "map_data.h"), "w", encoding="utf-8", newline="\n") as f:
        f.write("// Сгенерировано gen/gen_map.py (подложка: GTAVIMap by Jean Ropke, imagery (c) Rockstar Games).\n")
        f.write("#pragma once\n")
        f.write("#define CD_MAP_X0   (%.4ff)\n" % X0)
        f.write("#define CD_MAP_Y0   (%.4ff)\n" % Y0)
        f.write("#define CD_MAP_UPP  (%.6ff)\n" % UPP)
        f.write("#define CD_MAP_TW   %d\n" % TW)
        f.write("#define CD_MAP_TH   %d\n" % TH)
        f.write("#define CD_MAP_TX   %d\n" % TX)
        f.write("#define CD_MAP_TY   %d\n" % TY)
        f.write("#define CD_MAP_WPX  %d\n" % (W_PX))
        f.write("#define CD_MAP_HPX  %d\n" % (H_PX))
    total = sum(os.path.getsize(os.path.join(OUT, f)) for f in os.listdir(OUT))
    print("map tiles %dx%d, total %.1f MB" % (TX, TY, total / 1e6))


if __name__ == "__main__":
    main()
