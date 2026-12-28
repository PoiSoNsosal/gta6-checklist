# -*- coding: utf-8 -*-
"""Минимальный PMTiles v3 reader (внешние сообщения — только для одноразового дампа структуры)."""
import struct, gzip, urllib.request

URL = "https://map-tiles.b-cdn.net/assets/gtavi/day_v4.pmtiles"


def read_range(off, ln):
    req = urllib.request.Request(URL, headers={"Range": f"bytes={off}-{off + ln - 1}"})
    return urllib.request.urlopen(req).read()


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


def main():
    hdr = read_range(0, 127)
    (root_off, root_len, meta_off, meta_len, leaf_off, leaf_len, tile_off, tile_len,
     nadd, nent, ncont) = struct.unpack_from("<11Q", hdr, 8)
    root = parse_dir(read_range(root_off, root_len))
    print("root entries:", len(root), "leaf", leaf_len)
    entries = []
    lo, hi = 0, len(root)
    # root: (tile_id, run, len, off); leaf dirs referenced via run==0 with offset into leaf section
    for tid, run, ln, off in root:
        if run == 0:
            leaf = parse_dir(read_range(leaf_off + off, ln))
            entries.extend(leaf)
        else:
            entries.append((tid, run, ln, off))
    print("total entries:", len(entries))

    def tile_xy(tid):
        # PMTiles tile id → (z, x, y)
        acc = 0
        for z in range(33):
            n = 1 << (2 * z)
            if tid < acc + n:
                t = tid - acc
                return z, t >> z, t & ((1 << z) - 1)
            acc += n
        return None

    byz = {}
    for tid, run, ln, off in entries:
        z, x, y = tile_xy(tid)
        d = byz.setdefault(z, [0, 10 ** 9, 0, 10 ** 9, 0])
        d[0] += 1
        d[1] = min(d[1], x); d[2] = max(d[2], x)
        d[3] = min(d[3], y); d[4] = max(d[4], y)
    for z in sorted(byz):
        print("z=%2d tiles=%6d x=[%d..%d] y=[%d..%d]" % (z, *byz[z]))


if __name__ == "__main__":
    main()
