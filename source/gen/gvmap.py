# -*- coding: utf-8 -*-
"""Скачивание растровых тайлов из PMTiles GTAVIMap (day_v4) и склейка в PNG.

Использование: python gen/gvmap.py <zoom> <out.png> [--crop x0 y0 x1 y1 в долях 0..1]
Кэш тайлов: D:/GTA6mod/checklist-cpp/gen/cache_gvmap/z<z>_<x>_<y>.jpg
"""
import os
import struct
import sys
import time
import urllib.request
from concurrent.futures import ThreadPoolExecutor

from PIL import Image

URL = "https://map-tiles.b-cdn.net/assets/gtavi/day_v4.pmtiles"
CACHE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "cache_gvmap")
os.makedirs(CACHE, exist_ok=True)
_hdr = None
_entries = None


def read_range(off, ln):
    req = urllib.request.Request(URL, headers={"Range": f"bytes={off}-{off + ln - 1}"})
    for i in range(4):
        try:
            return urllib.request.urlopen(req, timeout=60).read()
        except Exception as e:  # noqa
            if i == 3:
                raise
            time.sleep(1.0 + i)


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


def parse_dir(buf, gz=True):
    import gzip
    if gz:
        buf = gzip.decompress(buf)
    n, p = read_varint(buf, 0)
    ids = [0] * n
    runs = [0] * n
    lens = [0] * n
    offs = [0] * n
    last = 0
    for i in range(n):
        d, p = read_varint(buf, p)
        last += d
        ids[i] = last
    for i in range(n):
        runs[i], p = read_varint(buf, p)
    for i in range(n):
        lens[i], p = read_varint(buf, p)
    for i in range(n):
        o, p = read_varint(buf, p)
        if o == 0:
            offs[i] = offs[i - 1] + lens[i - 1] if i > 0 else 0
        else:
            offs[i] = o - 1
    return list(zip(ids, runs, lens, offs))


def _rot(n, x, y, rx, ry):
    if ry == 0:
        if rx != 0:
            return n - 1 - y, n - 1 - x
        return y, x
    return x, y


def tile_id_to_zxy(i):
    c = 3 * i + 1
    z = (31 - (32 - c.bit_length())) >> 1 if c < 0x100000000 else (63 - (64 - (c >> 32).bit_length())) >> 1
    acc = ((1 << z) * (1 << z) - 1) // 3
    t = i - acc
    x = y = 0
    n = 1 << z
    s = 1
    while s < n:
        rx = s & int(t / 2)
        ry = s & int(t ^ rx)
        x, y = _rot(s, x, y, rx, ry)
        t //= 2
        x += rx
        y += ry
        s <<= 1
    return z, x, y


def load_index():
    global _hdr, _entries
    if _entries is not None:
        return
    hdr = read_range(0, 127)
    (root_off, root_len, meta_off, meta_len, leaf_off, leaf_len, tile_off, tile_len,
     nadd, nent, ncont) = struct.unpack_from("<11Q", hdr, 8)
    root = parse_dir(read_range(root_off, root_len))
    ent = []
    for tid, run, ln, off in root:
        if run == 0:
            ent.extend(parse_dir(read_range(leaf_off + off, ln)))
        else:
            ent.append((tid, run, ln, off))
    d = {}
    for tid, run, ln, off in ent:
        for k in range(max(1, run)):
            z, x, y = tile_id_to_zxy(tid + k)
            d[(z, x, y)] = (tile_off + off, ln)
    _hdr = (tile_off, tile_len)
    _entries = d


def tile_bytes(z, x, y):
    load_index()
    p = os.path.join(CACHE, f"z{z}_{x}_{y}.jpg")
    if os.path.isfile(p) and os.path.getsize(p) > 0:
        return open(p, "rb").read()
    e = _entries.get((z, x, y))
    if not e:
        return None
    off, ln = e
    data = read_range(off, ln)
    with open(p, "wb") as f:
        f.write(data)
    return data


def fetch_level(z):
    load_index()
    ts = sorted({(x, y) for (zz, x, y) in _entries if zz == z})
    xs = sorted({t[0] for t in ts})
    ys = sorted({t[1] for t in ts})
    x0, x1, y0, y1 = xs[0], xs[-1], ys[0], ys[-1]
    w, h = (x1 - x0 + 1) * 256, (y1 - y0 + 1) * 256
    img = Image.new("RGB", (w, h), (30, 60, 90))
    print(f"z={z}: tiles={len(ts)} grid={x1-x0+1}x{y1-y0+1} img={w}x{h}")
    todo = [(x, y) for (x, y) in ts]
    done = [0]

    def work(t):
        x, y = t
        try:
            b = tile_bytes(z, x, y)
            if not b:
                return None
            import io
            im = Image.open(io.BytesIO(b)).convert("RGB")
            return (x, y, im)
        except Exception as e:  # noqa
            print("tile fail", x, y, e)
            return None

    with ThreadPoolExecutor(max_workers=8) as ex:
        for r in ex.map(work, todo):
            done[0] += 1
            if done[0] % 32 == 0:
                print(" ", done[0], "/", len(todo), flush=True)
            if r:
                x, y, im = r
                img.paste(im, ((x - x0) * 256, (y - y0) * 256))
    return img, x0, y0, z


if __name__ == "__main__":
    z = int(sys.argv[1]) if len(sys.argv) > 1 else 12
    out = sys.argv[2] if len(sys.argv) > 2 else f"gvmap_z{z}.png"
    img, x0, y0, z = fetch_level(z)
    img.save(out)
    import json
    json.dump({"x0": x0, "y0": y0, "z": z}, open(out[:-4] + ".json", "w"))
    print("saved", out, img.size, "x0,y0=", x0, y0)
