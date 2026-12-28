# -*- coding: utf-8 -*-
"""Минималистичные иконки (PNG + встраиваемые RGBA-массивы) для порта на C++.
48x48, белый глиф с альфой (тинтуется draw_canvas'ом).
Выход: assets/icons/<name>.png  +  src/icons_data.cpp
"""
import os
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, '..')
OUT_PNG = os.path.join(ROOT, 'assets', 'icons')
OUT_CPP = os.path.join(ROOT, 'src', 'icons_data.cpp')
os.makedirs(OUT_PNG, exist_ok=True)

S = 48  # размер


def canvas():
    img = Image.new('L', (S, S), 0)
    return img, ImageDraw.Draw(img)


def rounded_outline(d, box, r, w):
    d.rounded_rectangle(box, radius=r, outline=255, width=w)


def draw_missions(d):
    # хлопушка: верхняя планка + корпус
    d.rounded_rectangle((9, 20, 39, 40), radius=4, outline=255, width=3)
    d.polygon([(8, 20), (40, 12), (40, 20), (8, 26)], fill=255)
    # полосочки в верхней планке (вырезы)
    for x in (15, 24, 33):
        d.line((x, 15, x - 4, 25), fill=0, width=4)


def draw_weapons(d):
    # пистолет
    d.rounded_rectangle((8, 16, 36, 24), radius=2, fill=255)          # ствол/затвор
    d.polygon([(24, 24), (34, 24), (31, 41), (23, 41)], fill=255)      # рукоять
    d.rectangle((24, 24, 27, 28), fill=255)
    d.rectangle((12, 24, 20, 27), fill=255)                            # спусковая скоба


def draw_vehicles(d):
    d.rounded_rectangle((7, 25, 41, 35), radius=4, fill=255)           # кузов
    d.polygon([(15, 25), (19, 17), (29, 17), (35, 25)], fill=255)      # крыша
    d.polygon([(19, 24), (21, 19), (28, 19), (32, 24)], fill=0)        # окно (вырез)
    for cx in (15, 33):
        d.ellipse((cx - 5, 30, cx + 5, 40), fill=255)
        d.ellipse((cx - 2, 33, cx + 2, 37), fill=0)


def draw_animals(d):
    d.ellipse((16, 24, 32, 38), fill=255)                              # подушечка
    for cx, cy in ((12, 21), (20, 15), (28, 15), (36, 21)):
        d.ellipse((cx - 4, cy - 4, cx + 4, cy + 4), fill=255)


def draw_collections(d):
    # стопка карточек (три скруглённых контура со сдвигом)
    for k in (2, 1, 0):
        d.rounded_rectangle((8 + k * 5, 10 + k * 5, 30 + k * 5, 36 + k * 5), radius=4, outline=255, width=3)


def draw_robberies(d):
    # мешок с деньгами
    d.ellipse((12, 18, 36, 40), fill=255)
    d.rectangle((20, 12, 28, 20), fill=255)
    d.polygon([(16, 14), (32, 14), (28, 12), (20, 12)], fill=255)
    d.ellipse((21, 24, 27, 34), fill=0)
    d.rectangle((23, 26, 25, 32), fill=255)


def draw_gyms(d):
    d.rectangle((14, 22, 34, 26), fill=255)
    d.rounded_rectangle((8, 15, 14, 33), radius=2, fill=255)
    d.rounded_rectangle((34, 15, 40, 33), radius=2, fill=255)
    d.rounded_rectangle((4, 19, 8, 29), radius=2, fill=255)
    d.rounded_rectangle((40, 19, 44, 29), radius=2, fill=255)


def draw_activities(d):
    # кубок
    d.rounded_rectangle((15, 9, 33, 25), radius=5, fill=255)
    d.polygon([(20, 25), (28, 25), (26, 32), (22, 32)], fill=255)
    d.rectangle((16, 34, 32, 38), fill=255)


def draw_clothing(d):
    # вешалка
    d.arc((20, 8, 28, 18), 200, 40, fill=255, width=3)
    d.line((24, 17, 24, 20), fill=255, width=3)
    d.line((24, 20, 7, 36), fill=255, width=3)
    d.line((24, 20, 41, 36), fill=255, width=3)
    d.line((7, 36, 41, 36), fill=255, width=3)
    d.line((24, 20, 24, 36), fill=255, width=2)


def draw_map(d):
    # пин
    d.ellipse((15, 8, 33, 26), fill=255)
    d.polygon([(17, 24), (31, 24), (24, 41)], fill=255)
    d.ellipse((21, 14, 27, 20), fill=0)


def draw_check(d):
    d.line((11, 25, 20, 34), fill=255, width=6, joint='curve')
    d.line((20, 34, 37, 13), fill=255, width=6, joint='curve')


def draw_gps(d):
    d.polygon([(24, 6), (37, 41), (24, 33), (11, 41)], fill=255)


def draw_star(d):
    d.polygon([(24, 5), (29, 19), (43, 24), (29, 29), (24, 43), (19, 29), (5, 24), (19, 19)], fill=255)


def draw_warn(d):
    d.line((24, 8, 43, 39), fill=255, width=4)
    d.line((24, 8, 5, 39), fill=255, width=4)
    d.line((5, 39, 43, 39), fill=255, width=4)
    d.line((24, 17, 24, 27), fill=255, width=4)
    d.ellipse((22, 30, 26, 34), fill=255)


def draw_search(d):
    d.ellipse((9, 9, 31, 31), outline=255, width=4)
    d.line((28, 28, 40, 40), fill=255, width=5)


def draw_book(d):
    d.rounded_rectangle((9, 9, 39, 39), radius=3, outline=255, width=3)
    d.line((16, 9, 16, 39), fill=255, width=3)
    d.line((21, 17, 34, 17), fill=255, width=3)
    d.line((21, 24, 34, 24), fill=255, width=3)
    d.line((21, 31, 30, 31), fill=255, width=3)


def draw_plus(d):
    d.line((24, 12, 24, 36), fill=255, width=5)
    d.line((12, 24, 36, 24), fill=255, width=5)


def draw_minus(d):
    d.line((12, 24, 36, 24), fill=255, width=5)


def draw_chevron(d):
    d.line((16, 14, 30, 24), fill=255, width=5)
    d.line((30, 24, 16, 34), fill=255, width=5)


def draw_lock(d):
    d.rounded_rectangle((11, 21, 37, 40), radius=4, fill=255)
    d.arc((15, 8, 33, 30), 180, 360, fill=255, width=4)
    d.ellipse((21, 26, 27, 32), fill=0)
    d.rectangle((23, 29, 25, 35), fill=0)


def draw_settings(d):
    # шестерёнка: 8 зубцов + кольцо + отверстие
    import math
    for k in range(8):
        a = k * math.pi / 4.0
        x1, y1 = 24 + math.cos(a) * 9, 24 + math.sin(a) * 9
        x2, y2 = 24 + math.cos(a) * 17, 24 + math.sin(a) * 17
        d.line((x1, y1, x2, y2), fill=255, width=6)
        r = 3.4
        d.ellipse((x2 - r, y2 - r, x2 + r, y2 + r), fill=255)
    d.ellipse((24 - 13, 24 - 13, 24 + 13, 24 + 13), fill=255)
    d.ellipse((24 - 5.5, 24 - 5.5, 24 + 5.5, 24 + 5.5), fill=0)


def draw_github(d):
    # git-ветка: три узла и линии (ссылка на GitHub)
    d.ellipse((7, 6, 19, 18), outline=255, width=3)
    d.ellipse((7, 30, 19, 42), outline=255, width=3)
    d.ellipse((29, 13, 41, 25), outline=255, width=3)
    d.line((13, 19, 13, 29), fill=255, width=3)
    d.line((13, 25, 24, 25), fill=255, width=3)
    d.line((24, 25, 30, 21), fill=255, width=3)


def draw_globe(d):
    # глобус (ссылка на сайт)
    d.ellipse((9, 9, 39, 39), outline=255, width=3)
    d.ellipse((17, 9, 31, 39), outline=255, width=3)
    d.line((9, 24, 39, 24), fill=255, width=3)
    d.line((12, 15, 36, 15), fill=255, width=3)
    d.line((12, 33, 36, 33), fill=255, width=3)


ICONS = {
    'missions': draw_missions, 'weapons': draw_weapons, 'vehicles': draw_vehicles,
    'animals': draw_animals, 'collections': draw_collections, 'robberies': draw_robberies,
    'gyms': draw_gyms, 'activities': draw_activities, 'clothing': draw_clothing,
    'map': draw_map, 'check': draw_check, 'gps': draw_gps, 'star': draw_star,
    'warn': draw_warn, 'search': draw_search, 'book': draw_book, 'plus': draw_plus,
    'minus': draw_minus, 'chevron': draw_chevron, 'lock': draw_lock,
    'settings': draw_settings, 'github': draw_github, 'globe': draw_globe,
}

# значки меток карты из GTAVIMap (assets/mapicons/*.png, 96x96 RGBA → 48x48 альфа)
MAPICONS = {
    'mcrim': 'criminals_blip.png', 'mweapon': 'blip_ambient_weapon.png', 'mcar': 'standout_vehicles_blip.png',
    'mfish': 'fishing_hotspots_blip.png', 'mchest': 'kentons_treasures_blip.png', 'msafe': 'safes_blip.png',
    'mgym': 'gyms_blip.png', 'mramp': 'stunt_jumps_blip.png', 'mpara': 'base_jumps_blip.png',
    'mrace': 'racing_challenges_blip.png', 'mcard': 'jack_of_hearts_blip.png', 'mmeteor': 'meteorites_blip.png',
    'mwatch': 'luxury_watches_blip.png', 'mbook': 'magazines_blip.png', 'mflam': 'cocaine_flamingos_blip.png',
    'mnote': 'unique_playlists_blip.png', 'mmedit': 'meditations_blip.png', 'mcam': '1010_murals_blip.png',
    'mflower': 'sculptures_blip.png', 'mstar': 'curiosities_blip.png', 'mland': 'landmarks_blip.png',
    'mmoon': 'ahol_street_art_blip.png',
}

names = list(ICONS.keys())
rgba_by_name = {}

for name, fn in ICONS.items():
    img, d = canvas()
    fn(d)
    img.save(os.path.join(OUT_PNG, name + '.png'))
    rgba = bytearray()
    px = img.load()
    for y in range(S):
        for x in range(S):
            a = px[x, y]
            rgba.extend((255, 255, 255, a))
    rgba_by_name[name] = bytes(rgba)

# значки-файлы (GTAVIMap): берём альфа-канал, 48x48
_mi_dir = os.path.join(ROOT, 'assets', 'mapicons')
for _mname, _fname in MAPICONS.items():
    _p = os.path.join(_mi_dir, _fname)
    if not os.path.isfile(_p):
        print('mapicon missing:', _p)
        continue
    _im = Image.open(_p).convert('RGBA')
    _a = _im.split()[3].resize((S, S), Image.LANCZOS)
    _a.save(os.path.join(OUT_PNG, _mname + '.png'))
    _rgba = bytearray()
    _px = _a.load()
    for _y in range(S):
        for _x in range(S):
            _rgba.extend((255, 255, 255, _px[_x, _y]))
    rgba_by_name[_mname] = bytes(_rgba)
    names.append(_mname)

# контактный лист для визуальной проверки
sheet = Image.new('RGBA', (S * len(names), S), (12, 12, 12, 255))
for i, name in enumerate(names):
    im = Image.open(os.path.join(OUT_PNG, name + '.png'))
    tint = Image.new('RGBA', (S, S), (185, 150, 255, 255))
    im2 = Image.merge('RGBA', (tint.split()[0], tint.split()[1], tint.split()[2], im))
    sheet.paste(im2, (i * S, 0), im2)
sheet.save(os.path.join(OUT_PNG, '_sheet.png'))

with open(os.path.join(OUT_CPP), 'w', encoding='utf-8', newline='\n') as f:
    f.write('// Сгенерировано gen/gen_icons.py: RGBA 48x48 (белый глиф + альфа), тинт через draw_canvas.\n')
    f.write('#include "icons_data.h"\n\n')
    for name in names:
        data = rgba_by_name[name]
        f.write('const unsigned char ICON_%s[%d] = {\n' % (name, len(data)))
        for i in range(0, len(data), 48):
            f.write(','.join(str(b) for b in data[i:i + 48]) + ',\n')
        f.write('};\n\n')
    f.write('const CDIconDef CD_ICONS[] = {\n')
    for name in names:
        f.write('  {"%s", ICON_%s, %d, %d},\n' % (name, name, S, S))
    f.write('};\nconst int CD_ICONS_N = %d;\n' % len(names))

    # ---- атлас: сетка COLS x ROWS, вокруг каждой иконки 2px прозрачного поля ----
    # ВАЖНО: VISE-оверлей: kMaxLiveCanvasDim = 1024, kMaxLiveCanvasPixels = 1M → одна строка 23*52=1196 НЕ создаётся
    # (create_canvas вернул 0 — все иконки пропали в 2.1.0). Держим атлас в 1024x1024.
    PAD = 2
    CELL = S + PAD * 2
    COLS = 12
    ROWS = (len(names) + COLS - 1) // COLS
    atlas_w, atlas_h = COLS * CELL, ROWS * CELL
    assert atlas_w <= 1024 and atlas_h <= 1024 and atlas_w * atlas_h <= 1024 * 1024, 'atlas exceeds VISE live canvas limits'
    atlas = Image.new('L', (atlas_w, atlas_h), 0)
    for i, name in enumerate(names):
        im = Image.open(os.path.join(OUT_PNG, name + '.png'))
        atlas.paste(im, ((i % COLS) * CELL + PAD, (i // COLS) * CELL + PAD))
    atlas.save(os.path.join(OUT_PNG, '_atlas.png'))
    rgba_atlas = bytearray()
    apx = atlas.load()
    for y in range(atlas_h):
        for x in range(atlas_w):
            rgba_atlas.extend((255, 255, 255, apx[x, y]))
    f.write('\n// Атлас иконок: сетка %d x %d клеток по %dpx (48 + 2px поля), иконка i: col=i%%%d, row=i/%d. Один canvas на все иконки.\n' % (COLS, ROWS, CELL, COLS, COLS))
    f.write('const unsigned char ICON_ATLAS[%d] = {\n' % len(rgba_atlas))
    for i in range(0, len(rgba_atlas), 48):
        f.write(','.join(str(b) for b in rgba_atlas[i:i + 48]) + ',\n')
    f.write('};\n')
    f.write('const int CD_ATLAS_W = %d;\nconst int CD_ATLAS_H = %d;\nconst int CD_ATLAS_CELL = %d;\nconst int CD_ATLAS_COLS = %d;\n' % (atlas_w, atlas_h, CELL, COLS))

with open(os.path.join(ROOT, 'src', 'icons_data.h'), 'w', encoding='utf-8', newline='\n') as f:
    f.write('''// Сгенерировано gen/gen_icons.py. НЕ РЕДАКТИРОВАТЬ.
#pragma once
struct CDIconDef { const char* name; const unsigned char* rgba; int w, h; };
extern const CDIconDef CD_ICONS[];
extern const int CD_ICONS_N;
extern const unsigned char ICON_ATLAS[];   // RGBA8, CD_ATLAS_W x CD_ATLAS_H (сетка CD_ATLAS_COLS)
extern const int CD_ATLAS_W;
extern const int CD_ATLAS_H;
extern const int CD_ATLAS_CELL;            // клетка атласа (48 + 2*2 поля)
extern const int CD_ATLAS_COLS;            // число клеток в строке атласа (остальное — следующие строки)
''')

print('icons:', len(names), '->', OUT_PNG)
