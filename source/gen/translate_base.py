# -*- coding: utf-8 -*-
"""Машинный перевод всех уникальных RU-строк базы чек-листа (desc/info/appear/where/warn/subs) -> EN.
Пишет прогресс в en_mt.json (ru -> en). Запуск: python gen/translate_base.py
"""
import os, sys, json, time, threading, urllib.request, urllib.parse
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
DEVBUILD = os.path.join(os.path.dirname(HERE), '..', 'checklist-dev', 'build')
sys.path.insert(0, DEVBUILD)
from devlib import all_tabs  # noqa: E402

OUT = os.path.join(DEVBUILD, 'en_mt.json')
FIELD = {8: "desc", 9: "info", 12: "appear", 13: "where", 16: "warn"}


def collect():
    tabs = all_tabs()
    seen = {}
    for ti, (t, mods) in enumerate(tabs):
        for m in mods:
            for it in m['items']:
                for k in FIELD:
                    v = it[k] if len(it) > k else None
                    if isinstance(v, str) and v.strip():
                        seen.setdefault(v, 0)
                subs = it[10] if len(it) > 10 else ''
                if isinstance(subs, str) and subs.strip():
                    for p in subs.split('|'):
                        if p.strip():
                            seen.setdefault(p, 0)
    return list(seen.keys())


def translate_batch(lines, tries=4):
    q = "\n".join(lines)
    url = "https://translate.googleapis.com/translate_a/single?client=gtx&sl=ru&tl=en&dt=t&q=" + urllib.parse.quote(q)
    last = None
    for t in range(tries):
        try:
            req = urllib.request.Request(url, headers={"User-Agent": "Mozilla/5.0"})
            raw = urllib.request.urlopen(req, timeout=60).read().decode("utf-8")
            d = json.loads(raw)
            out = "".join(seg[0] for seg in d[0] if seg and seg[0])
            got = out.split("\n")
            if len(got) == len(lines):
                return got
            last = "lines %d != %d" % (len(got), len(lines))
        except Exception as e:
            last = str(e)[:120]
        time.sleep(1.5 * (t + 1))
    raise RuntimeError("batch failed: " + str(last))


def main():
    strings = collect()
    res = {}
    if os.path.exists(OUT):
        res = json.load(open(OUT, encoding="utf-8"))
    todo = [s for s in strings if s not in res]
    print("total", len(strings), "done", len(res), "todo", len(todo), flush=True)
    # разбить на батчи по ~3000 символов
    batches = []
    cur, cur_len = [], 0
    for s in todo:
        if cur and (cur_len + len(s) > 3000 or len(cur) >= 40):
            batches.append(cur); cur, cur_len = [], 0
        cur.append(s); cur_len += len(s) + 1
    if cur:
        batches.append(cur)
    print("batches", len(batches), flush=True)
    lock = threading.Lock()
    done = [0]

    def work(b):
        try:
            got = translate_batch(b)
        except Exception as e:
            print("ERR batch:", e, flush=True)
            return
        with lock:
            for a, g in zip(b, got):
                res[a] = g
            done[0] += 1
            if done[0] % 5 == 0:
                json.dump(res, open(OUT, "w", encoding="utf-8"), ensure_ascii=False, indent=0)
                print("progress", len(res), "/", len(strings), flush=True)

    with ThreadPoolExecutor(max_workers=6) as ex:
        list(ex.map(work, batches))
    json.dump(res, open(OUT, "w", encoding="utf-8"), ensure_ascii=False, indent=0)
    print("DONE", len(res), "of", len(strings), flush=True)


if __name__ == "__main__":
    main()
