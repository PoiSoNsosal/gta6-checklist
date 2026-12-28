# -*- coding: utf-8 -*-
"""Генератор превью-картинок для карточек (2.2.0).

Источник: галерея LootGoblin Tracker (runtime/gallery/items/*.webp + studio/*.webp) +
server/collection_details.json (хэш → image, title → image), standout_details.json (машины по имени),
weaponkit_map.json (уникальное оружие).

Матчинг: 1) хэш (коллекции, животные) 2) оружие weaponkit hash 3) имя/заголовок (norm, префикс)
         3b) транспорт: studio-рендеры LootGoblin (280 шт.: slug/name/label + алиасы для 7 выдающихся машин)
         4) fallback: одна картинка на группу (самая частая у найденных; для групп без находок — первая из
         категории LootGoblin, напр. c_meteor → rocks, c_doubloon → coins)
         5) транспорт без studio-рендера (обычные машины v_other и пр.): аккуратная заглушка-силуэт
         по классу техники (купе/пикап/катер/самолёт/вертолёт/мотоцикл…), 480×270.

Выход: assets/photos/<id>.jpg — натуральные пропорции, макс. сторона 480 px, JPEG q85.
       src/photos_index.h/.cpp — CD_PHOTO_IDS[]
Запуск: python gen/gen_photos.py [--install]
"""
import json
import os
import re
import shutil
import sys
import unicodedata
from collections import Counter, defaultdict

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
DEVBUILD = os.path.join(os.path.dirname(ROOT), "checklist-dev", "build")
sys.path.insert(0, DEVBUILD)
from devlib import all_tabs, load_db  # noqa: E402

LGT = os.environ.get("LGT_DIR", r"C:/Users/user/AppData/Local/Temp/lgtitems")
GALLERY = os.path.join(LGT, "runtime", "gallery")
OUT = os.path.join(ROOT, "assets", "photos")
INSTALL_DIR = os.environ.get("CHECKLIST_PHOTOS_DIR", r"D:/Games/vodka-continued/scripts/checklist_photos")
MAXS = 480
BG = (14, 12, 22)

# выдающиеся машины, у которых имя в чек-листе отличается от label/name/slug LootGoblin
VEH_STUDIO_ALIAS = {
    432: "studio/wymans-67-dominator-buggy.webp",
    461: "studio/valiant-tempesta.webp",
    533: "studio/1776-phantom.webp",
    765: "studio/venturas-blvd-elegy.webp",
    1054: "studio/rauls-coquette-classic.webp",
    1059: "studio/lacewing-maverick.webp",
    1060: "studio/rauls-coquette-classic.webp",
}

# группа коллекций → категория LootGoblin для fallback-картинки
GRP2CAT = {
    "c_meteor": "rocks", "c_doubloon": "coins", "c_flamingo": "flamingos", "c_watch": "watches",
    "c_mag": "magazines", "c_stylemag": "style", "c_ahol": "street", "c_treasure": "kenton",
    "c_waink_cur": "scans", "c_waink_land": "scans", "c_waink_scul": "scans", "c_waink_tag": "scans",
    "c_waink_peewee": "scans", "c_underwater": "scans", "c_shipwreck": "kenton", "c_bottle": "coins",
    "c_medit": "scans", "c_playlist": "scans", "c_murals": "scans", "c_comics": "magazines",
    "c_bookswap": "books", "c_chest": "kenton",
}


def norm(s):
    s = unicodedata.normalize("NFKD", s or "").lower()
    s = "".join(c for c in s if not unicodedata.combining(c))
    return re.sub(r"[^a-z0-9а-я]+", "", s)


# ---------------------------------------------------------------------------
# Заглушки для техники без studio-рендера: силуэт по классу (480×270, 16:9)
# ---------------------------------------------------------------------------
def _veh_shape(info):
    c = (info or "").split(" · ")[0].strip().lower()
    if "мотоцикл" in c: return "moto"
    if "велосипед" in c: return "bike"
    if "катер" in c or "лодк" in c: return "boat"
    if "самолёт" in c or "самолет" in c: return "plane"
    if "вертолёт" in c or "вертолет" in c: return "heli"
    if "военн" in c: return "tank"
    if "пикап" in c: return "pickup"
    if any(k in c for k in ("фургон", "коммерческ", "промышленн", "спецтехник", "сервисн", "служебн")): return "truck"
    return "car"


def _veh_font(sz):
    for fn in ("segoeuib.ttf", "segoeui.ttf", "arialbd.ttf", "arial.ttf"):
        try:
            return ImageFont.truetype(os.path.join(r"C:\Windows\Fonts", fn), sz)
        except Exception:  # noqa
            pass
    return ImageFont.load_default()


def draw_vehicle_placeholder(info, name=""):
    W, H = 480, 270
    im = Image.new("RGB", (W, H), BG)
    px = im.load()
    # вертикальный градиент + мягкое свечение в центре
    c1, c2 = (15, 12, 25), (31, 23, 52)
    for y in range(H):
        t = y / (H - 1)
        r = int(c1[0] + (c2[0] - c1[0]) * t)
        g = int(c1[1] + (c2[1] - c1[1]) * t)
        b = int(c1[2] + (c2[2] - c1[2]) * t)
        for x in range(W):
            dx = (x - W * 0.5) / (W * 0.42)
            dy = (y - H * 0.50) / (H * 0.46)
            d = dx * dx + dy * dy
            glow = max(0.0, 1.0 - d) ** 2 * 0.55
            px[x, y] = (min(255, int(r + 46 * glow)), min(255, int(g + 30 * glow)), min(255, int(b + 92 * glow)))
    d = ImageDraw.Draw(im, "RGBA")
    body = (222, 212, 246, 255)
    shade = (150, 136, 196, 255)
    glass = (58, 48, 92, 255)
    dark = (22, 17, 36, 255)
    rim = (206, 194, 238, 255)
    shape = _veh_shape(info)

    def wheel(cx, cy, r, r_in=None):
        d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=dark, outline=shade, width=4)
        ri = r_in if r_in is not None else r * 0.45
        d.ellipse((cx - ri, cy - ri, cx + ri, cy + ri), fill=shade)
        d.ellipse((cx - ri * 0.45, cy - ri * 0.45, cx + ri * 0.45, cy + ri * 0.45), fill=dark)

    # тень под техникой
    d.ellipse((46, 196, 434, 224), fill=(8, 6, 14, 170))
    if shape == "car":
        d.polygon([(44, 182), (58, 158), (112, 148), (150, 110), (248, 102), (318, 110), (370, 142), (422, 150), (436, 168), (436, 184)], fill=body)
        d.polygon([(70, 176), (436, 176), (436, 184), (44, 184)], fill=shade)
        d.polygon([(160, 118), (244, 110), (306, 116), (342, 138), (160, 138)], fill=glass)
        d.line((226, 110, 226, 138), fill=body, width=5)
        wheel(138, 184, 30); wheel(352, 184, 30)
    elif shape == "pickup":
        d.polygon([(40, 182), (52, 160), (120, 146), (148, 110), (236, 106), (274, 136), (436, 136), (442, 160), (442, 182)], fill=body)
        d.polygon([(160, 118), (232, 114), (258, 138), (160, 138)], fill=glass)
        d.rectangle((276, 140, 436, 148), fill=shade)
        wheel(128, 184, 31); wheel(362, 184, 31)
    elif shape == "truck":
        d.rounded_rectangle((44, 72, 296, 184), radius=10, fill=body)
        d.rounded_rectangle((56, 84, 284, 164), radius=6, fill=glass)
        d.polygon([(300, 118), (360, 126), (414, 146), (428, 168), (428, 184), (296, 184)], fill=body)
        d.polygon([(308, 130), (354, 138), (392, 156), (308, 156)], fill=glass)
        d.rectangle((44, 172, 428, 184), fill=shade)
        wheel(128, 186, 28); wheel(360, 186, 28)
    elif shape == "moto":
        for cx in (122, 356):
            d.ellipse((cx - 36, 186 - 36, cx + 36, 186 + 36), outline=shade, width=9)
            d.ellipse((cx - 20, 186 - 20, cx + 20, 186 + 20), fill=dark)
        d.polygon([(110, 186), (176, 138), (258, 134), (318, 172), (282, 186), (232, 166), (186, 158), (140, 188)], fill=body)
        d.line((262, 134, 300, 106), fill=rim, width=8)
        d.line((284, 106, 326, 104), fill=rim, width=8)
        d.ellipse((212, 128, 258, 152), fill=shade)
    elif shape == "bike":
        for cx in (120, 360):
            d.ellipse((cx - 44, 188 - 44, cx + 44, 188 + 44), outline=shade, width=6)
        d.line([(120, 188), (206, 144), (300, 188), (206, 176), (120, 188)], fill=body, width=7)
        d.line([(206, 144), (338, 140), (360, 188)], fill=body, width=7)
        d.line([(338, 140), (326, 112)], fill=rim, width=7)
        d.line((308, 112, 348, 112), fill=rim, width=7)
        d.line((182, 128, 216, 128), fill=rim, width=7)
    elif shape == "boat":
        d.polygon([(36, 172), (444, 172), (392, 212), (100, 212)], fill=body)
        d.polygon([(36, 172), (444, 172), (432, 184), (52, 184)], fill=shade)
        d.polygon([(148, 172), (184, 142), (304, 142), (340, 172)], fill=body)
        d.polygon([(196, 152), (240, 132), (296, 132), (316, 152)], fill=glass)
        d.line((360, 158, 470, 158), fill=rim, width=4)
        d.line((330, 178, 400, 188), fill=shade, width=4)
    elif shape == "plane":
        d.polygon([(30, 170), (116, 150), (366, 136), (444, 150), (398, 170), (140, 180)], fill=body)
        d.polygon([(196, 164), (292, 116), (336, 118), (284, 166)], fill=shade)
        d.polygon([(52, 162), (20, 118), (46, 122), (96, 158)], fill=shade)
        for i in range(5):
            d.ellipse((150 + i * 30, 146, 160 + i * 30, 156), fill=glass)
    elif shape == "heli":
        d.ellipse((138, 126, 314, 202), fill=body)
        d.polygon([(288, 158), (430, 150), (432, 162), (300, 178)], fill=body)
        d.ellipse((408, 140, 444, 176), outline=shade, width=6)
        d.line((226, 124, 226, 134), fill=shade, width=7)
        d.line((84, 120, 376, 114), fill=rim, width=7)
        d.ellipse((186, 142, 260, 172), fill=glass)
        d.line((176, 186, 168, 200, 282, 200, 276, 186), fill=shade, width=6)
        d.line((160, 192, 296, 192), fill=shade, width=6)
    elif shape == "tank":
        d.rounded_rectangle((48, 168, 434, 218), radius=20, fill=dark, outline=shade, width=4)
        for i in range(6):
            d.ellipse((72 + i * 58, 182, 112 + i * 58, 204), fill=shade)
        d.polygon([(74, 168), (120, 140), (360, 140), (408, 168)], fill=body)
        d.rounded_rectangle((184, 106, 306, 142), radius=8, fill=shade)
        d.line((300, 120, 448, 110), fill=rim, width=10)
    else:
        d.polygon([(44, 182), (60, 156), (150, 110), (320, 108), (388, 144), (436, 166), (436, 184)], fill=body)
        d.polygon([(166, 122), (238, 116), (238, 142), (166, 142)], fill=glass)
        d.polygon([(246, 116), (312, 116), (360, 142), (246, 142)], fill=glass)
        wheel(142, 184, 31); wheel(350, 184, 31)

    cls = (info or "").split(" · ")[0].strip()
    if cls:
        f = _veh_font(21)
        tw = d.textlength(cls, font=f)
        x = (W - tw) * 0.5
        d.text((x, 232), cls, font=f, fill=(196, 186, 224, 235))
    # тонкая рамка-акцент
    d.rounded_rectangle((6, 6, W - 7, H - 7), radius=14, outline=(150, 120, 220, 60), width=2)
    return im


def main():
    cd = json.load(open(os.path.join(LGT, "server", "collection_details.json"), encoding="utf-8"))
    stand = json.load(open(os.path.join(LGT, "server", "standout_details.json"), encoding="utf-8"))
    wk = json.load(open(os.path.join(LGT, "vendor", "gta6-weapons-data", "weaponkit_map.json"), encoding="utf-8"))
    tabs = all_tabs()
    items = []
    for ti, (t, mods) in enumerate(tabs):
        for m in mods:
            for it in m["items"]:
                grp = it[3] or ""
                tb = it[11] if len(it) > 11 and it[11] else ti + 1
                if tb == 9: tb = 10                       # одежда 9 → 10 (2.2.0: вкладка «Активности»)
                if tb == 8 and grp.startswith("t_"): tb = 9
                items.append(dict(id=it[0], name=it[1] or "", ru=it[2] or "", grp=grp, tabi=tb,
                                  info=(it[9] if len(it) > 9 else "") or ""))
    by_id = {it["id"]: it for it in items}

    pic, src = {}, {}

    def img_path(rel):
        p = os.path.join(GALLERY, rel.replace("/", os.sep))
        return p if os.path.isfile(p) else None

    # 1) коллекции и животные по хэшу
    coll = load_db("checklist_db_collectables")
    all_by_hash = {}
    for cat, v in cd.items():
        for h, e in (v.get("items") or {}).items():
            if e.get("image"):
                all_by_hash.setdefault(h.lower(), e["image"])
    for row in coll["items"]:
        h = "%08x" % (int(row[0]) & 0xFFFFFFFF)
        if h in all_by_hash:
            p = img_path(all_by_hash[h])
            if p:
                pic[int(row[1])] = p; src[int(row[1])] = "hash"

    disc = load_db("checklist_db_discoverables")
    an = cd.get("animals", {}).get("items", {})
    for row in disc["animals"]:
        h = "%08x" % (int(row[0]) & 0xFFFFFFFF)
        e = an.get(h)
        if e and e.get("image"):
            p = img_path(e["image"])
            if p:
                pic[int(row[1])] = p; src[int(row[1])] = "animal"

    # 2) оружие: имя → weaponkit hash → collection_details.weapons
    wnorm = {}
    for k in wk["kits"]:
        if k.get("label"):
            wnorm.setdefault(norm(k["label"]), k["hash"])
    cw = cd.get("weapons", {}).get("items", {})
    for it in items:
        if it["tabi"] == 2 and it["grp"] == "w_unique":
            h = wnorm.get(norm(it["name"]))
            if h and h in cw and cw[h].get("image"):
                p = img_path(cw[h]["image"])
                if p:
                    pic[it["id"]] = p; src[it["id"]] = "weapon"

    # 3) по названию/заголовку (norm + префикс)
    by_name = {}
    for cat, v in cd.items():
        for h, e in (v.get("items") or {}).items():
            t = e.get("title")
            if t and e.get("image"):
                p = img_path(e["image"])
                if p:
                    by_name.setdefault(norm(t), p)
    for it in items:
        if it["id"] in pic:
            continue
        n = norm(it["name"])
        if not n:
            continue
        p = by_name.get(n)
        if not p and len(n) >= 6:
            for k, v in by_name.items():
                if k.startswith(n) or n.startswith(k):
                    p = v; break
        if p:
            pic[it["id"]] = p; src[it["id"]] = "name"

    # 3b) транспорт: studio-рендеры LootGoblin (280 шт., standout_details.json / extended_catalog.json)
    try:
        ec = json.load(open(os.path.join(LGT, "server", "extended_catalog.json"), encoding="utf-8"))
        studio = ec.get("standouts") or []
    except Exception:  # noqa
        studio = []
    s_slug, s_name, s_label, s_img = {}, {}, {}, {}
    for s in studio:
        img = s.get("image") or ""
        if not img:
            continue
        p = img_path(img)
        if not p:
            continue
        det = s.get("details") or {}
        slug = det.get("slug") or os.path.splitext(os.path.basename(img))[0]
        for key, dct, val in ((slug, s_slug, p), (det.get("name"), s_name, p), (s.get("label"), s_label, p)):
            k = norm(key)
            if k:
                dct.setdefault(k, p)
        s_img[img] = p
    veh_studio = 0
    for it in items:
        if it["id"] in pic or it["tabi"] != 3:
            continue
        al = VEH_STUDIO_ALIAS.get(it["id"])
        p = s_img.get(al) if al else None
        n = norm(it["name"])
        if not p and n:
            p = s_slug.get(n) or s_name.get(n) or s_label.get(n)
        if p:
            pic[it["id"]] = p; src[it["id"]] = "vehicle-studio"; veh_studio += 1

    # 4) fallback: одна картинка на группу коллекций
    by_grp = defaultdict(Counter)
    for iid, p in pic.items():
        if by_id[iid]["tabi"] == 5:
            by_grp[by_id[iid]["grp"]][p] += 1
    cat_first = {}
    for cat, v in cd.items():
        for h, e in (v.get("items") or {}).items():
            if e.get("image"):
                p = img_path(e["image"])
                if p:
                    cat_first.setdefault(cat, p); break
    for it in items:
        if it["id"] in pic or it["tabi"] != 5:
            continue
        g = it["grp"]
        c = by_grp.get(g)
        if c:
            pic[it["id"]] = c.most_common(1)[0][0]; src[it["id"]] = "group"
        elif g in GRP2CAT and GRP2CAT[g] in cat_first:
            pic[it["id"]] = cat_first[GRP2CAT[g]]; src[it["id"]] = "group-cat"

    # ---- конвертация ----
    os.makedirs(OUT, exist_ok=True)
    for f in os.listdir(OUT):
        if f.endswith(".jpg"):
            os.remove(os.path.join(OUT, f))
    ok, fail = {}, 0
    for iid, p in sorted(pic.items()):
        try:
            im = Image.open(p)
            if im.mode in ("RGBA", "LA", "P"):
                im2 = Image.new("RGB", im.size, BG)
                im = im.convert("RGBA")
                im2.paste(im, mask=im.split()[-1])
                im = im2
            im = im.convert("RGB")
            if max(im.size) > MAXS:
                im.thumbnail((MAXS, MAXS), Image.LANCZOS)
            im.save(os.path.join(OUT, "%d.jpg" % iid), "JPEG", quality=85, optimize=True)
            ok[iid] = os.path.getsize(os.path.join(OUT, "%d.jpg" % iid))
        except Exception as e:  # noqa
            fail += 1
            print("FAIL", iid, p, e)

    # 5) транспорт без фото: заглушка-силуэт по классу техники (480×270 JPEG q85)
    veh_ph = 0
    for it in items:
        if it["tabi"] != 3 or it["id"] in ok:
            continue
        try:
            im = draw_vehicle_placeholder(it["info"], it["name"])
            fp = os.path.join(OUT, "%d.jpg" % it["id"])
            im.save(fp, "JPEG", quality=85, optimize=True)
            ok[it["id"]] = os.path.getsize(fp)
            src[it["id"]] = "vehicle-placeholder"
            veh_ph += 1
        except Exception as e:  # noqa
            fail += 1
            print("FAIL placeholder", it["id"], e)

    ids = sorted(ok)
    with open(os.path.join(ROOT, "src", "photos_index.h"), "w", encoding="utf-8", newline="\n") as f:
        f.write("// Сгенерировано gen/gen_photos.py. НЕ РЕДАКТИРОВАТЬ.\n#pragma once\n#include <cstdint>\n")
        f.write("extern const uint16_t CD_PHOTO_IDS[];\nextern const int CD_PHOTO_IDS_N;\n")
    with open(os.path.join(ROOT, "src", "photos_index.cpp"), "w", encoding="utf-8", newline="\n") as f:
        f.write("// Сгенерировано gen/gen_photos.py. НЕ РЕДАКТИРОВАТЬ.\n#include \"photos_index.h\"\n")
        f.write("const uint16_t CD_PHOTO_IDS[] = {\n")
        for i in range(0, len(ids), 24):
            f.write("  " + ",".join(str(x) for x in ids[i:i + 24]) + ",\n")
        f.write("};\nconst int CD_PHOTO_IDS_N = %d;\n" % len(ids))

    c = Counter(src[i] for i in ids)
    ct = Counter(by_id[i]["tabi"] for i in ids)
    print("фото:", len(ids), "ошибок:", fail, "итого %.1f МБ" % (sum(ok.values()) / 1e6),
          "средний %d КБ" % ((sum(ok.values()) // max(1, len(ok))) // 1024))
    print("источник:", dict(c))
    print("вкладки:", dict(sorted(ct.items())))
    if "--install" in sys.argv:
        os.makedirs(INSTALL_DIR, exist_ok=True)
        for f in os.listdir(INSTALL_DIR):
            if f.endswith(".jpg"):
                os.remove(os.path.join(INSTALL_DIR, f))
        for f in os.listdir(OUT):
            if f.endswith(".jpg"):
                shutil.copy2(os.path.join(OUT, f), os.path.join(INSTALL_DIR, f))
        print("скопировано в", INSTALL_DIR)


if __name__ == "__main__":
    main()
