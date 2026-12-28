# -*- coding: utf-8 -*-
"""Генератор пирамиды тайлов подложки карты (2.2.0) из локального PMTiles GTAVIMap day_v4.

Вход:  %TEMP%/gvmap_day_v4.pmtiles (скачанный day_v4.pmtiles, 187 МБ)
Выход: assets/map/map_L<k>_<col>_<row>.jpg   (L0 — обзор 4.6875 ю/px, L1=z14 1.5, L2=z15 0.75, L3=z16 0.375)
       src/map_data.h (CD_MAP_X0/Y0, уровни: upp, cols, rows)
Запуск: python gen/gen_map_tiles.py [--only 1,2,3]
"""
import gzip
import io
import json
import os
import struct
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
PMT = os.environ.get("GV_PMT", r"C:/Users/user/AppData/Local/Temp/gvmap_day_v4.pmtiles")
OUT = os.path.join(ROOT, "assets", "map")
X0, Y0 = -11200.0, 10100.0
WW, WH = 14400.0, 19200.0          # мир, юнитов
TS = 1024                           # размер выходного тайла
LEVELS = [  # (k, зум источника или None, upp)
    (0, None, 4.6875),
    (1, 14, 1.5),
    (2, 15, 0.75),
    (3, 16, 0.375),
]


def read_varint(buf, pos):
    result = 0
    shift = 0
    while True:
        b = buf[pos]
        pos += 1
        result |= (b & 0x7F) << shift
        if not (b & 0x80):
            break
        shift += 7
    return result, pos


def parse_dir(buf):
    buf = gzip.decompress(buf)
    n, p = read_varint(buf, 0)
    ids = [0] * n; runs = [0] * n; lens = [0] * n; offs = [0] * n
    last = 0
    for i in range(n):
        d, p = read_varint(buf, p); last += d; ids[i] = last
    for i in range(n):
        runs[i], p = read_varint(buf, p)
    for i in range(n):
        lens[i], p = read_varint(buf, p)
    for i in range(n):
        o, p = read_varint(buf, p)
        offs[i] = (offs[i - 1] + lens[i - 1]) if (o == 0 and i > 0) else (o - 1 if o else 0)
    return list(zip(ids, runs, lens, offs))


def rot(n, x, y, rx, ry):
    if ry == 0:
        if rx != 0:
            return n - 1 - y, n - 1 - x
        return y, x
    return x, y


def tile_id_to_zxy(i):
    # PMTiles: c = 3*i + 1; z = floor((bit_length(c) - 1) / 2). В Python int бесконечной
    # точности, поэтому отдельная 32-битная ветка не нужна (она ломала z16: id >= 2^32).
    c = 3 * i + 1
    z = (c.bit_length() - 1) >> 1
    acc = ((1 << z) * (1 << z) - 1) // 3
    t = i - acc
    x = y = 0
    n = 1 << z
    s = 1
    while s < n:
        rx = s & int(t / 2)
        ry = s & int(t ^ rx)
        x, y = rot(s, x, y, rx, ry)
        t //= 2
        x += rx; y += ry
        s <<= 1
    return z, x, y


def load_index():
    f = open(PMT, "rb")
    hdr = f.read(127)
    (root_off, root_len, meta_off, meta_len, leaf_off, leaf_len, tile_off, tile_len,
     nadd, nent, ncont) = struct.unpack_from("<11Q", hdr, 8)
    f.seek(root_off); root = parse_dir(f.read(root_len))
    ent = []
    for tid, run, ln, off in root:
        if run == 0:
            f.seek(leaf_off + off); ent.extend(parse_dir(f.read(ln)))
        else:
            ent.append((tid, run, ln, off))
    idx = {}
    for tid, run, ln, off in ent:
        for k in range(max(1, run)):
            z, x, y = tile_id_to_zxy(tid + k)
            idx[(z, x, y)] = (tile_off + off, ln)
    return f, idx


def main():
    only = None
    if "--only" in sys.argv:
        only = {int(x) for x in sys.argv[sys.argv.index("--only") + 1].split(",")}
    f, idx = load_index()
    os.makedirs(OUT, exist_ok=True)
    # удалим старые map_<c>_<r>.jpg (L0 старого формата)
    for fn in os.listdir(OUT):
        if fn.startswith("map_") and fn.endswith(".jpg") and fn.count("_") == 2:
            os.remove(os.path.join(OUT, fn))

    meta_levels = []
    for k, z, upp in LEVELS:
        cols = int((WW / upp + TS - 1) // TS)
        rows = int((WH / upp + TS - 1) // TS)
        meta_levels.append((k, upp, cols, rows))
        if only is not None and k not in only:
            continue
        if k == 0:
            # L0 уже нарезан gen_map.py из gvmap_z13.png → копируем/перекодируем как L0
            src = os.path.join(HERE, "gvmap_z13.png")
            im = Image.open(src).convert("RGB")
            # мир L0: px = (x - X0)/4.6875 → соответствует нашему кропу 4800x6400 (z13 3 ю/px) → ресайз
            kz = 4.6875 / 3.0
            w0 = int(round(WW / 3.0)); h0 = int(round(WH / 3.0))
            bx0 = (X0 + 15872.0) / 3.0          # 130048*8 - 4064*256 == 0 для z13
            by0 = (13312.0 - Y0) / 3.0
            crop = im.crop((int(round(bx0)), int(round(by0)), int(round(bx0 + w0)), int(round(by0 + h0))))
            crop = crop.resize((cols * TS, rows * TS), Image.LANCZOS)
            for j in range(rows):
                for i in range(cols):
                    crop.crop((i * TS, j * TS, (i + 1) * TS, (j + 1) * TS)).save(
                        os.path.join(OUT, "map_L0_%d_%d.jpg" % (i, j)), "JPEG", quality=84, optimize=True)
            print("L0: %dx%d tiles" % (cols, rows))
            continue

        fz = 2.0 ** (z - 10)
        # world px (z) = (x+15872)*fz/24 + 130048*fz ;  level px = (x - X0)/upp
        shift_x = 130048.0 * fz + (X0 + 15872.0) / upp
        shift_y = 130048.0 * fz + (13312.0 - Y0) / upp
        n = 0
        for j in range(rows):
            for i in range(cols):
                tile = Image.new("RGB", (TS, TS), (84, 156, 180))
                px0 = i * TS + shift_x
                py0 = j * TS + shift_y
                tx0 = int(px0 // 256); tx1 = int((px0 + TS - 1) // 256)
                ty0 = int(py0 // 256); ty1 = int((py0 + TS - 1) // 256)
                for ty in range(ty0, ty1 + 1):
                    for tx in range(tx0, tx1 + 1):
                        e = idx.get((z, tx, ty))
                        if not e:
                            continue
                        f.seek(e[0]); data = f.read(e[1])
                        try:
                            sim = Image.open(io.BytesIO(data)).convert("RGB")
                        except Exception:
                            continue
                        dx = int(tx * 256 - px0); dy = int(ty * 256 - py0)
                        tile.paste(sim, (dx, dy))
                        n += 1
                tile.save(os.path.join(OUT, "map_L%d_%d_%d.jpg" % (k, i, j)), "JPEG", quality=82, optimize=True)
        print("L%d (z%d, %.4g ю/px): %dx%d tiles, src pasted %d" % (k, z, upp, cols, rows, n))
    f.close()

    with open(os.path.join(ROOT, "src", "map_data.h"), "w", encoding="utf-8", newline="\n") as fh:
        fh.write("// Сгенерировано gen/gen_map_tiles.py (подложка: GTAVIMap by Jean Ropke, imagery (c) Rockstar Games).\n")
        fh.write("#pragma once\n")
        fh.write("#define CD_MAP_X0   (%.4ff)\n" % X0)
        fh.write("#define CD_MAP_Y0   (%.4ff)\n" % Y0)
        fh.write("#define CD_MAP_WW   (%.4ff)\n" % WW)
        fh.write("#define CD_MAP_WH   (%.4ff)\n" % WH)
        fh.write("#define CD_MAP_TW   %d\n" % TS)
        fh.write("#define CD_MAP_NLEV %d\n" % len(meta_levels))
        fh.write("struct CDMapLev { float upp; int cols, rows; };\n")
        fh.write("static const CDMapLev CD_MAP_LEV[CD_MAP_NLEV] = {\n")
        for k, upp, cols, rows in meta_levels:
            fh.write("  {%.6ff, %d, %d},   // L%d\n" % (upp, cols, rows, k))
        fh.write("};\n")
    total = sum(os.path.getsize(os.path.join(OUT, x)) for x in os.listdir(OUT))
    print("итого %.1f МБ, файлов %d" % (total / 1e6, len(os.listdir(OUT))))


if __name__ == "__main__":
    main()
