#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""Генерирует docs/banner.png (1280x720) и docs/icon.png (256x256) для репозитория/PortWatch.

Запуск из корня репозитория:  python source/gen/gen_docs_images.py
Нужен Pillow. Иконка: тёмный скруглённый квадрат в палитре мода (фон #0b0a10, accent #a66bff),
галочка — маска из assets/icons/check.png, «100%» — Segoe UI Bold.
"""
import math
import os
import sys

from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
DOCS = os.path.join(ROOT, "docs")
SHOTS = os.path.join(DOCS, "screenshots")
ICONS = os.path.join(ROOT, "source", "assets", "icons")

BG = (11, 10, 16)
ACCENT = (166, 107, 255)
ACCENT2 = (110, 74, 235)
TEXT = (242, 237, 255)

FONT_B = "C:/Windows/Fonts/segoeuib.ttf"


def rounded_mask(size, radius):
    ss = 4
    m = Image.new("L", (size * ss, size * ss), 0)
    d = ImageDraw.Draw(m)
    d.rounded_rectangle([0, 0, size * ss - 1, size * ss - 1], radius=radius * ss, fill=255)
    return m.resize((size, size), Image.LANCZOS)


def make_banner():
    src = os.path.join(SHOTS, "menu.png")
    im = Image.open(src).convert("RGB")
    # ровно 16:9
    w, h = im.size
    want_h = round(w * 9 / 16)
    if want_h != h:
        if want_h < h:
            top = (h - want_h) // 2
            im = im.crop((0, top, w, top + want_h))
        else:
            want_w = round(h * 16 / 9)
            left = (w - want_w) // 2
            im = im.crop((left, 0, left + want_w, h))
    im = im.resize((1280, 720), Image.LANCZOS)
    out = os.path.join(DOCS, "banner.png")
    im.save(out, optimize=True)
    print("banner:", out, im.size)


def make_icon(size=256):
    ss = 4
    S = size * ss
    r = int(size * 0.235) * ss
    # фон: вертикальный градиент + фиолетовое свечение сверху
    bg = Image.new("RGB", (S, S), BG)
    px = bg.load()
    cx, cy = S * 0.5, S * 0.40
    rad = S * 0.62
    for y in range(S):
        t = y / (S - 1)
        top = (int(38 + (BG[0] - 38) * t), int(28 + (BG[1] - 28) * t), int(84 + (BG[2] - 84) * t))
        for x in range(S):
            dd = math.hypot(x - cx, y - cy) / rad
            g = max(0.0, 1.0 - dd)
            g = g * g * 0.55
            px[x, y] = (
                min(255, int(top[0] + (ACCENT[0] - top[0]) * g)),
                min(255, int(top[1] + (ACCENT[1] - top[1]) * g)),
                min(255, int(top[2] + (ACCENT[2] - top[2]) * g)),
            )
    # звёзды-точки как в фоне меню
    d = ImageDraw.Draw(bg, "RGBA")
    stars = [(0.16, 0.20), (0.82, 0.14), (0.24, 0.78), (0.78, 0.82), (0.88, 0.42), (0.08, 0.55), (0.62, 0.08), (0.42, 0.90)]
    for sx, sy in stars:
        rr = S * 0.008
        d.ellipse([sx * S - rr, sy * S - rr, sx * S + rr, sy * S + rr], fill=(242, 237, 255, 110))

    # галочка: векторная (толстые линии со скруглёнными концами), свечение за ней
    def stroke(layer_draw, pts, width, fill):
        for i in range(len(pts) - 1):
            layer_draw.line([pts[i], pts[i + 1]], fill=fill, width=width)
        r = width // 2
        for (px_, py_) in pts:
            layer_draw.ellipse([px_ - r, py_ - r, px_ + r, py_ + r], fill=fill)

    pts = [(S * 0.305, S * 0.400), (S * 0.435, S * 0.525), (S * 0.705, S * 0.235)]
    sw = int(S * 0.098)
    chk_full = Image.new("L", (S, S), 0)
    stroke(ImageDraw.Draw(chk_full), pts, sw, 255)
    chk_full = chk_full.filter(ImageFilter.GaussianBlur(S * 0.004))
    glow = chk_full.filter(ImageFilter.GaussianBlur(S * 0.05))
    acc_layer = Image.new("RGB", (S, S), ACCENT)
    bg = Image.composite(Image.blend(bg, acc_layer, 0.60), bg, glow.point(lambda v: int(v * 0.70)))
    bg = Image.composite(Image.new("RGB", (S, S), TEXT), bg, chk_full)

    # «100%» внизу
    d = ImageDraw.Draw(bg, "RGBA")
    f = ImageFont.truetype(FONT_B, int(size * 0.205) * ss)
    label = "100%"
    bb = d.textbbox((0, 0), label, font=f)
    tw, th = bb[2] - bb[0], bb[3] - bb[1]
    tx = (S - tw) // 2 - bb[0]
    ty = int(S * 0.650) - bb[1]
    # лёгкая тень
    d.text((tx + ss, ty + ss), label, font=f, fill=(0, 0, 0, 150))
    d.text((tx, ty), label, font=f, fill=TEXT + (255,))

    # рамка
    bw = int(size * 0.028) * ss
    d.rounded_rectangle([bw // 2, bw // 2, S - bw // 2 - 1, S - bw // 2 - 1], radius=r, outline=ACCENT + (235,), width=bw)

    im = bg.resize((size, size), Image.LANCZOS).convert("RGBA")
    mask = rounded_mask(size, int(size * 0.235))
    im.putalpha(mask)
    out = os.path.join(DOCS, "icon.png")
    im.save(out, optimize=True)
    print("icon:", out, im.size)


def main():
    os.makedirs(DOCS, exist_ok=True)
    make_banner()
    make_icon()


if __name__ == "__main__":
    sys.exit(main())
