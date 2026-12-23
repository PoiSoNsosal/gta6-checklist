#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""Собирает 16:9-картики галереи docs/gallery/*.png (1280x720) для PortWatch из обрезанных
фрагментов docs/screenshots/*.png (кропы сделаны с настоящих 1920x1080 скриншотов игры).

Запуск из корня репозитория: python source/gen/gen_docs_gallery.py  (нужен Pillow)
"""
import math
import os

from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
DOCS = os.path.join(ROOT, "docs")
SHOTS = os.path.join(DOCS, "screenshots")
OUT = os.path.join(DOCS, "gallery")

W, H = 1280, 720
BG = (11, 10, 16)
PANEL = (21, 19, 29)
BORDER = (75, 61, 128)
ACCENT = (166, 107, 255)
TEXT = (242, 237, 255)
DIM = (143, 133, 173)
ORANGE = (255, 179, 92)
RED = (255, 122, 92)
TEAL = (99, 219, 207)

F_BOLD = "C:/Windows/Fonts/segoeuib.ttf"
F_REG = "C:/Windows/Fonts/segoeui.ttf"


def font(bold, size):
    return ImageFont.truetype(F_BOLD if bold else F_REG, size)


def background(glow_xy=(0.5, 0.38)):
    """Тёмный фон в палитре мода: градиент + фиолетовое свечение + звёзды."""
    im = Image.new("RGB", (W, H), BG)
    px = im.load()
    cx, cy = W * glow_xy[0], H * glow_xy[1]
    rad = W * 0.72
    for y in range(H):
        t = y / (H - 1)
        top = (int(24 - 13 * t), int(19 - 9 * t), int(52 - 36 * t))
        for x in range(W):
            d = math.hypot(x - cx, y - cy) / rad
            g = max(0.0, 1.0 - d)
            g = g * g * 0.55
            px[x, y] = (
                min(255, int(top[0] + (ACCENT[0] - top[0]) * g * 0.45)),
                min(255, int(top[1] + (ACCENT[1] - top[1]) * g * 0.45)),
                min(255, int(top[2] + (ACCENT[2] - top[2]) * g * 0.45)),
            )
    d = ImageDraw.Draw(im, "RGBA")
    stars = [(0.08, 0.12), (0.22, 0.07), (0.36, 0.16), (0.55, 0.06), (0.72, 0.12), (0.90, 0.08),
             (0.94, 0.30), (0.06, 0.42), (0.88, 0.55), (0.10, 0.72), (0.30, 0.86), (0.52, 0.94),
             (0.70, 0.88), (0.93, 0.80), (0.42, 0.28), (0.64, 0.22), (0.16, 0.56), (0.80, 0.70)]
    for i, (sx, sy) in enumerate(stars):
        r = 1.6 if i % 3 else 2.4
        a = 150 if i % 2 else 95
        d.ellipse([sx * W - r, sy * H - r, sx * W + r, sy * H + r], fill=TEXT + (a,))
    return im


def round_mask(w, h, rad):
    ss = 3
    m = Image.new("L", (w * ss, h * ss), 0)
    ImageDraw.Draw(m).rounded_rectangle([0, 0, w * ss - 1, h * ss - 1], radius=rad * ss, fill=255)
    return m.resize((w, h), Image.LANCZOS)


def paste_rounded(base, img, x, y, rad=14, border=BORDER, shadow=True):
    w, h = img.size
    if shadow:
        sh = Image.new("RGBA", (w + 60, h + 60), (0, 0, 0, 0))
        ImageDraw.Draw(sh).rounded_rectangle([30, 34, 30 + w, 34 + h], radius=rad, fill=(0, 0, 0, 190))
        sh = sh.filter(ImageFilter.GaussianBlur(16))
        base.paste(sh, (x - 30, y - 30), sh)
    base.paste(img.convert("RGB"), (x, y), round_mask(w, h, rad))
    d = ImageDraw.Draw(base, "RGBA")
    d.rounded_rectangle([x, y, x + w - 1, y + h - 1], radius=rad, outline=border + (255,), width=2)
    return base


def header(base, title, subtitle, y0=52, s1=46, s2=23, after=34):
    d = ImageDraw.Draw(base, "RGBA")
    f1, f2 = font(True, s1), font(False, s2)
    d.text((64, y0), title, font=f1, fill=TEXT + (255,))
    bb = d.textbbox((64, y0), title, font=f1)
    # акцентная черта под заголовком
    d.rounded_rectangle([64, bb[3] + 14, 64 + 56, bb[3] + 19], radius=2, fill=ACCENT + (255,))
    if subtitle:
        d.text((64, bb[3] + 30), subtitle, font=f2, fill=DIM + (255,))
        sb = d.textbbox((64, bb[3] + 30), subtitle, font=f2)
        return sb[3] + after
    return bb[3] + 14 + after


def chip(d, x, y, text, color, size=20):
    f = font(True, size)
    bb = d.textbbox((0, 0), text, font=f)
    tw, th = bb[2] - bb[0], bb[3] - bb[1]
    pad = 14
    d.rounded_rectangle([x, y, x + tw + pad * 2, y + th + pad * 1.4], radius=(th + pad * 1.4) // 2,
                        fill=color + (36,), outline=color + (200,), width=2)
    d.text((x + pad - bb[0], y + pad * 0.7 - bb[1]), text, font=f, fill=color + (255,))
    return x + tw + pad * 2


def make_card_expanded():
    base = background((0.5, 0.30))
    y = header(base, "Карточка пункта раскрывается целиком",
               "глава и группа · «только Люсия / Джейсон» · предупреждение · описание · подзадачи · координаты", y0=112)
    src = Image.open(os.path.join(SHOTS, "card_expanded.png")).convert("RGB")
    tw = 1152
    im = src.resize((tw, round(src.height * tw / src.width)), Image.LANCZOS)
    x = (W - tw) // 2
    y += 18
    paste_rounded(base, im, x, y)
    y += im.height + 34
    d = ImageDraw.Draw(base, "RGBA")
    cx = x
    cx = chip(d, cx, y, "ПРОПУСКАЕМОЕ", ORANGE)
    cx = chip(d, cx + 14, y, "ТОЧКА НЕВОЗВРАТА", RED)
    cx = chip(d, cx + 14, y, "WARN", RED)
    cx = chip(d, cx + 14, y, "GPS / Ammu-Nation", ACCENT)
    d.text((x, y + 56), "429 подзадач-чекбоксов · кнопки GPS и «ближайший Ammu-Nation» прямо в карточке",
           font=font(False, 21), fill=DIM + (255,))
    base.save(os.path.join(OUT, "card_expanded.png"), optimize=True)


def make_notifications():
    base = background((0.72, 0.45))
    src = Image.open(os.path.join(SHOTS, "notifications.png")).convert("RGB")
    th = 584
    im = src.resize((round(src.width * th / src.height), th), Image.LANCZOS)
    x = W - im.width - 56
    y = (H - th) // 2 + 10
    paste_rounded(base, im, x, y, rad=16)
    # левая колонка: заголовок и пункты
    d = ImageDraw.Draw(base, "RGBA")
    f1, f2 = font(True, 44), font(False, 22)
    d.text((60, 84), "Уведомления", font=f1, fill=TEXT + (255,))
    d.rounded_rectangle([60, 152, 116, 157], radius=2, fill=ACCENT + (255,))
    d.text((60, 176), "мастер-выключатель и 10 категорий", font=f2, fill=DIM + (255,))
    items = [("Сюжет и миссии", ACCENT), ("Автоотметка: оружие, коллекции, животные,", ACCENT),
             ("транспорт, ограбления", ACCENT), ("Рядом: транспорт / животные / прочее", TEAL),
             ("Системные (GPS и пр.)", TEAL)]
    yy = 244
    f3 = font(False, 23)
    for t, c in items:
        d.ellipse([64, yy + 9, 76, yy + 21], fill=c + (255,))
        d.text((90, yy), t, font=f3, fill=TEXT + (230,))
        yy += 36 if not t.endswith(",") else 30
    yy += 16
    d.text((60, yy), "Тост с градиентной полосой-таймером,", font=f3, fill=TEXT + (230,))
    d.text((60, yy + 32), "звук и выезд — поверх игры.", font=f3, fill=TEXT + (230,))
    base.save(os.path.join(OUT, "notifications.png"), optimize=True)


def make_toasts():
    base = background((0.5, 0.42))
    y = header(base, "Тосты поверх игры",
               "находка рядом · автоотметка · предупреждение о пропускаемом («Точка невозврата»)",
               y0=40, s1=40, s2=21, after=4)
    names = [("toast_nearby.png", "Рядом находка"), ("toast_robbery.png", "Автоотмечено: ограбление"),
             ("toast_warning.png", "Предупреждение о пропускаемом")]
    ims = [Image.open(os.path.join(SHOTS, n)).convert("RGB") for n, _ in names]
    tw = 800
    scaled = [im.resize((tw, round(im.height * tw / im.width)), Image.LANCZOS) for im in ims]
    gap = 16
    total = sum(s.height for s in scaled) + gap * (len(scaled) - 1)
    y = max(y, (H - total) // 2 + 12)
    x = (W - tw) // 2
    for s in scaled:
        paste_rounded(base, s, x, y, rad=16)
        y += s.height + gap
    base.save(os.path.join(OUT, "toasts.png"), optimize=True)


def main():
    os.makedirs(OUT, exist_ok=True)
    make_card_expanded()
    make_notifications()
    make_toasts()
    for n in sorted(os.listdir(OUT)):
        im = Image.open(os.path.join(OUT, n))
        print(n, im.size, round(im.size[0] / im.size[1], 3))


if __name__ == "__main__":
    main()
