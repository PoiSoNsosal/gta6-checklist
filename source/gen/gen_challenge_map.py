# -*- coding: utf-8 -*-
"""Генератор карты челленджей для save_sync: hash -> id пункта чек-листа.

Источник: lpdata/data-menus/challenges.jsonl (80 челленджей: category 1..8 x number 1..10,
stat.ItemId — имя стата, joaat которого лежит в сейв-блоке Challenges 3000010d как
$0xb96168ee.$data, а завершённость — $0x5b6d61b8) + Luau-база чек-листа (вкладка activities,
группы ch_combat..ch_vehicle).

Запуск:  python gen/gen_challenge_map.py   (из D:\\GTA6mod\\checklist-cpp)
Выход:   scripts/save_sync/challenge_map.json
"""
import os, sys, json, re

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
DEVBUILD = os.path.join(ROOT, '..', 'checklist-dev', 'build')
sys.path.insert(0, DEVBUILD)
from devlib import all_tabs  # noqa: E402

CH_PATH = os.path.join(DEVBUILD, 'lpdata', 'data-menus', 'challenges.jsonl')
OUT_DIR = os.path.join(ROOT, 'scripts', 'save_sync')
OUT_PATH = os.path.join(OUT_DIR, 'challenge_map.json')

CAT_GROUP = {
    'Combat': 'ch_combat',
    'Criminal': 'ch_criminal',
    'Exploration': 'ch_exploration',
    'Fitness': 'ch_fitness',
    'Shopping': 'ch_shopping',
    'Sports': 'ch_sports',
    'Survival': 'ch_survival',
    'Vehicle': 'ch_vehicle',
}


def joaat(s):
    h = 0
    for b in str(s).lower().encode('utf-8'):
        h = (h + b) & 0xFFFFFFFF
        h = (h + (h << 10)) & 0xFFFFFFFF
        h ^= (h >> 6)
    h = (h + (h << 3)) & 0xFFFFFFFF
    h ^= (h >> 11)
    h = (h + (h << 15)) & 0xFFFFFFFF
    return h


def norm(s):
    return re.sub(r'[^a-z0-9]+', ' ', str(s).lower()).strip()


def main():
    chs = [json.loads(l) for l in open(CH_PATH, encoding='utf-8') if l.strip()]
    assert len(chs) == 80, len(chs)

    # пункты чек-листа: вкладка activities, группы ch_*
    grp_items = {}
    grp_label = {}
    for t, mods in all_tabs():
        if t.get('code') != 'activities':
            continue
        for m in mods:
            for g in (m.get('groups') or []):
                grp_items.setdefault(g['code'], [])
                grp_label[g['code']] = g.get('ru')
            for it in m['items']:
                g = it[3] if len(it) > 3 else ''
                if g in CAT_GROUP.values():
                    grp_items.setdefault(g, []).append(it)

    by_hash, by_id = {}, {}
    errors = []
    for c in chs:
        cat, num = c['category'], int(c['number'])
        gcode = CAT_GROUP.get(cat)
        if not gcode:
            errors.append('unknown category %r (%s)' % (cat, c['id']))
            continue
        items = grp_items.get(gcode, [])
        if len(items) != 10:
            errors.append('%s: items=%d' % (gcode, len(items)))
            continue
        if not (1 <= num <= 10):
            errors.append('%s: number=%d' % (c['id'], num))
            continue
        it = items[num - 1]
        if norm(it[1]) != norm(c['name']):
            errors.append('%s (%s #%d): checklist=%r != catalog=%r' % (c['id'], cat, num, it[1], c['name']))
        item_id = int(it[0])
        item_name = c['stat']['ItemId']
        h = joaat(item_name)
        hs = '%08x' % h
        if h in by_hash:
            errors.append('duplicate hash %s (%s / %s)' % (hs, by_hash[h], item_id))
        if item_id in by_id:
            errors.append('duplicate id %d' % item_id)
        by_hash[hs] = item_id
        by_id[str(item_id)] = {
            'hash': hs, 'item': item_name, 'name': c['name'], 'ru': it[2],
            'category': cat, 'number': num, 'group': gcode,
            'award_hash': c['award_hash'],
        }

    for gcode in CAT_GROUP.values():
        if len(grp_items.get(gcode, [])) != 10:
            errors.append('%s: items=%d != 10' % (gcode, len(grp_items.get(gcode, []))))
    if errors:
        print('ERRORS:')
        for e in errors[:40]:
            print('  ', e)
        sys.exit(1)

    os.makedirs(OUT_DIR, exist_ok=True)
    doc = {
        'source': 'challenges.jsonl + checklist groups ch_* (hash = joaat(stat.ItemId))',
        'count': len(by_hash),
        'by_hash': dict(sorted(by_hash.items())),
        'by_id': dict(sorted(by_id.items(), key=lambda kv: int(kv[0]))),
    }
    with open(OUT_PATH, 'w', encoding='utf-8', newline='\n') as f:
        json.dump(doc, f, ensure_ascii=False, indent=1, sort_keys=False)
        f.write('\n')
    print('OK: %d challenges -> %s' % (len(by_hash), OUT_PATH))
    print('  groups:', ', '.join('%s=%d' % (g, len(grp_items[g])) for g in CAT_GROUP.values()))
    print('  ids: %d..%d' % (min(by_hash.values()), max(by_hash.values())))

    # необязательная сверка с дампом сейва (если есть в TEMP)
    dump = os.path.join(os.environ.get('TEMP', ''), 'gta6_save_blocks', '3000010d.json')
    if os.path.exists(dump):
        try:
            d = json.load(open(dump, encoding='utf-8'))
            outer = d['$0x7a47cb05']['$0x3000010d']['$0x0d01aa6b']
            seen = 0
            known = 0
            done = []
            for o in outer:
                for it in o.get('$0x272d68ad', []):
                    raw = (it.get('$0xb96168ee') or {}).get('$data')
                    if not raw:
                        continue
                    seen += 1
                    hs = raw.lower().replace('0x', '').zfill(8)
                    if hs in by_hash:
                        known += 1
                        if it.get('$0x5b6d61b8') is True:
                            done.append(by_hash[hs])
            print('  dump: items=%d, известных чек-листу=%d, выполнено=%d -> %s' %
                  (seen, known, len(done), sorted(done)))
        except Exception as e:
            print('  dump check skipped:', e)


if __name__ == '__main__':
    main()
