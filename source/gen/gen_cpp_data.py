# -*- coding: utf-8 -*-
"""Генератор C++ данных для порта чек-листа -> src/checklist_data.h/.cpp.
Запуск:  python gen/gen_cpp_data.py   (из D:\\Games\\vodka\\checklist-cpp)"""
import os, sys, json

HERE = os.path.dirname(os.path.abspath(__file__))
DEVBUILD = os.path.join(os.path.dirname(HERE), '..', 'checklist-dev', 'build')
sys.path.insert(0, DEVBUILD)
from devlib import all_tabs, load_db  # noqa: E402

OUT = os.path.join(HERE, '..', 'src')
os.makedirs(OUT, exist_ok=True)

pool = bytearray(b'\0')
_poff = {'': 0}

def add_str(s):
    if not s:
        return 0
    o = _poff.get(s)
    if o is not None:
        return o
    o = len(pool)
    pool.extend(s.encode('utf-8'))
    pool.append(0)
    _poff[s] = o
    return o

# --- английские переводы описаний (gen/en_translations.json: ru -> en) ---
EN_PATH = os.path.join(HERE, 'en_translations.json')
EN = json.load(open(EN_PATH, encoding='utf-8')) if os.path.exists(EN_PATH) else {}
_missing_en = set()

def tr(s):
    if not s:
        return ''
    e = EN.get(s)
    if e is None:
        _missing_en.add(s)
        return ''
    return e

CAT_EN = {
    'cards': 'Collectible cards (sets)',
    'kenton': 'Kenton Treasures',
    'waink_scul': 'WAiNK: sculptures',
    'waink_land': 'WAiNK: landmarks',
    'waink_cur': 'WAiNK: curiosities',
    'meteor': 'Meteorites',
    'doubloon': 'Gold doubloons',
}

# 2.2.0: «Испытания» (вкладка 8) — только игровые челленджи (группы ch_*),
# активности/спорт (t_*: прыжки, гонки, рыбалка, охота…) — отдельная вкладка 9,
# одежда — вкладка 10. ID предметов 1..8781 не меняются (совместимость сохранений).
tabs = []
for _t, _mods in all_tabs():
    if _t['code'] == 'activities':
        _ch_mods, _t_mods = [], []
        for _m in _mods:
            _ch_g = [g for g in (_m.get('groups') or []) if g['code'].startswith('ch_')]
            _t_g = [g for g in (_m.get('groups') or []) if g['code'].startswith('t_')]
            _ch_i = [it for it in _m['items'] if str(it[3]).startswith('ch_')]
            _t_i = [it for it in _m['items'] if str(it[3]).startswith('t_')]
            if _ch_i:
                _cm = dict(_m)
                if _ch_g: _cm['groups'] = _ch_g
                _cm['items'] = _ch_i
                _ch_mods.append(_cm)
            if _t_i:
                _tm = dict(_m)
                if _t_g: _tm['groups'] = _t_g
                _tm['items'] = _t_i
                _t_mods.append(_tm)
        tabs.append((dict(_t, code='challenges', ru='Испытания'), _ch_mods))
        tabs.append((dict(_t, code='activities', ru='Активности'), _t_mods))
    else:
        tabs.append((_t, _mods))
items_out, groups_out, sub_strings, sub_strings_en, tab_rows = [], [], [], [], []

cur_id = 0
for ti, (t, mods) in enumerate(tabs):
    first_id = cur_id + 1
    grp_first = len(groups_out)
    for m in mods:
        if m.get('groups'):
            for g in m['groups']:
                groups_out.append((add_str(g['code']), add_str(g['ru'])))
            break
    grp_n = len(groups_out) - grp_first
    ids = []
    for m in mods:
        for it in m['items']:
            cur_id += 1
            ids.append(it[0])

            def g(k, d=None):
                return it[k] if len(it) > k else d

            name = g(1, '') or ''
            ru = g(2, '') or ''
            grp = g(3, '') or ''
            flags = int(g(4, 0) or 0)
            ch = int(g(5, 0) or 0)
            x = float(g(6, 0) or 0)
            y = float(g(7, 0) or 0)
            desc = g(8, '') or ''
            info = g(9, '') or ''
            subs = g(10, '') or ''
            tabi = int(g(11, 0) or (ti + 1)) or (ti + 1)
            if tabi == 9:
                tabi = 10         # одежда: старая вкладка 9 → 10
            if tabi == 8 and str(grp).startswith('t_'):
                tabi = 9          # активности/спорт → новая вкладка 9
            assert tabi == ti + 1, (it[0], tabi, ti + 1, grp)
            appear = g(12, '') or ''
            where = g(13, '') or ''
            approx = int(g(14, 0) or 0)
            who = (g(15, '') or '')[:1]
            warn = g(16, '') or ''
            ux = float(g(17, 0) or 0)
            uy = float(g(18, 0) or 0)

            if subs:
                parts = subs.split('|')
                sf = len(sub_strings)
                for p in parts:
                    sub_strings.append(add_str(p))
                    sub_strings_en.append(add_str(tr(p)))
                sn = len(parts)
            else:
                sf, sn = 0xFFFF, 0

            items_out.append(dict(
                id=it[0], tabi=tabi, flags=flags, ch=(ch if ch else -1), approx=approx, who=who,
                subs_first=sf, subs_n=sn, x=x, y=y, ux=ux, uy=uy,
                s_name=add_str(name), s_ru=add_str(ru), s_grp=add_str(grp),
                s_desc=add_str(desc), s_info=add_str(info), s_appear=add_str(appear),
                s_where=add_str(where), s_warn=add_str(warn),
                s_desc_en=add_str(tr(desc)), s_info_en=add_str(tr(info)), s_appear_en=add_str(tr(appear)),
                s_where_en=add_str(tr(where)), s_warn_en=add_str(tr(warn))))
    tab_rows.append(dict(code=t['code'], ru=t['ru'], first_id=first_id, count=len(ids),
                         grp_first=grp_first, grp_n=grp_n, s_code=add_str(t['code']), s_ru=add_str(t['ru'])))

TOTAL, NSUB = len(items_out), len(sub_strings)
assert TOTAL == 8781, TOTAL
assert NSUB == 429, NSUB
for i, it in enumerate(items_out):
    assert it['id'] == i + 1, (i, it['id'])
acc = 0
for it in items_out:
    if it['subs_n']:
        assert it['subs_first'] == acc, (it['id'], it['subs_first'], acc)
        acc += it['subs_n']
assert acc == NSUB

# --- дубликаты одежды (gen/dupes_map.json) -> flags |= 0x80 + CD_DUPMAP ---
dupes = {}
_dm = os.path.join(HERE, 'dupes_map.json')
if os.path.exists(_dm):
    dupes = {int(k): int(v) for k, v in json.load(open(_dm, encoding='utf-8')).items()}
_dup_pairs = []
for _h, _k in sorted(dupes.items()):
    assert 1 <= _h <= TOTAL and 1 <= _k <= TOTAL and _h != _k
    items_out[_h - 1]['flags'] |= 0x80
    _dup_pairs.append((_h, _k))
VISIBLE_TOTAL = sum(1 for it in items_out if not (it['flags'] & 0x80))
print('dupes hidden:', len(_dup_pairs), 'visible total:', VISIBLE_TOTAL)

wkeys = sorted(load_db('checklist_db_weapon_keys'))
clo_keys = sorted(load_db('checklist_db_clothing_keys'))
shops = load_db('checklist_db_shops')
coll = load_db('checklist_db_collectables')
disc = load_db('checklist_db_discoverables')
cats = coll['cats']
cat_idx = {c['code']: i for i, c in enumerate(cats)}
cats_out = [(int(c['hash']) & 0xFFFFFFFF, add_str(c['code']), add_str(c['ru']), add_str(CAT_EN.get(c['code']) or tr(c['ru']))) for c in cats]
colitems = [(int(row[0]) & 0xFFFFFFFF, int(row[1]), cat_idx[row[2]]) for row in coll['items']]
disc_a = [(int(p[0]) & 0xFFFFFFFF, int(p[1])) for p in disc['animals']]
disc_v = [(int(p[0]) & 0xFFFFFFFF, int(p[1])) for p in disc['vehicles']]
for _, iid in wkeys + clo_keys:
    assert 1 <= iid <= TOTAL
for row in colitems:
    assert 1 <= row[1] <= TOTAL
for pair in disc_a + disc_v:
    assert 1 <= pair[1] <= TOTAL

# ---- запись ----
def esc_bytes(data, per_line=90):
    return ['"' + ''.join('\\%03o' % b for b in data[i:i + per_line]) + '"'
            for i in range(0, len(data), per_line)]

HDR = r'''// Сгенерировано gen/gen_cpp_data.py из Luau-модулей. НЕ РЕДАКТИРОВАТЬ ВРУЧНУЮ.
#pragma once
#include <cstdint>

struct CDItem {
    float    x, y, ux, uy;
    uint32_t s_name, s_ru, s_grp, s_desc, s_info, s_appear, s_where, s_warn; // смещения в CD_POOL (0 = "")
    uint32_t s_desc_en, s_info_en, s_appear_en, s_where_en, s_warn_en; // EN-переводы (0 = нет перевода)
    uint16_t id;          // 1..CD_TOTAL
    uint16_t subs_first;  // индекс первого суб-бита (0..428), 0xFFFF = нет подзадач
    uint8_t  tabi;        // 1..10 (8 Испытания, 9 Активности, 10 Одежда)
    uint8_t  flags;       // 1 missable, 2 ponr, 4 optional
    uint8_t  approx;
    uint8_t  subs_n;
    int8_t   ch;          // глава (-1 = нет)
    char     who;         // 0, 'L', 'J'
    uint16_t _pad[3];
};
static_assert(sizeof(CDItem) == 84, "CDItem layout");

struct CDTab { uint16_t first_id, count, grp_first, grp_n; uint32_t s_code, s_ru; };
struct CDGroup { uint32_t s_code, s_ru; };
struct CDPair { uint32_t hash; uint16_t id; };
struct CDCat { uint32_t hash; uint32_t s_code, s_ru, s_en; };
struct CDColItem { uint32_t hash; uint16_t id; uint8_t cat; uint8_t _pad; };
struct CDPoint { float x, y; };

extern const CDItem    CD_ITEMS[];
extern const int       CD_TOTAL;      // 8781
extern const int       CD_NSUB;       // 429
extern const char      CD_POOL[];
extern const uint32_t  CD_POOL_SIZE;
extern const uint32_t  CD_SUB_STR[];  // [CD_NSUB] смещения в CD_POOL
extern const uint32_t  CD_SUB_STR_EN[]; // [CD_NSUB] EN-переводы суб-строк
extern const CDTab     CD_TABS[];     // [CD_NTABS], tabi = индекс+1
extern const int       CD_NTABS;
extern const CDGroup   CD_GROUPS[];
extern const CDPair    CD_WKEYS[];     extern const int CD_WKEYS_N;
extern const CDPair    CD_CLO_KEYS[];  extern const int CD_CLO_KEYS_N;
extern const CDCat     CD_CATS[];      extern const int CD_CATS_N;
extern const CDColItem CD_COLITEMS[];  extern const int CD_COLITEMS_N;
extern const CDPair    CD_DISC_A[];    extern const int CD_DISC_A_N;
extern const CDPair    CD_DISC_V[];    extern const int CD_DISC_V_N;
extern const CDPoint   CD_SHOPS[];     extern const int CD_SHOPS_N;
extern const int       CD_VISIBLE_TOTAL;   // элементов без скрытых дублей
struct CDDup { uint16_t hidden, keep; };
extern const CDDup     CD_DUPMAP[];    extern const int CD_DUPMAP_N;
'''

with open(os.path.join(OUT, 'checklist_data.h'), 'w', encoding='utf-8', newline='\n') as f:
    f.write(HDR)

with open(os.path.join(OUT, 'checklist_data.cpp'), 'w', encoding='utf-8', newline='\n') as f:
    w = f.write
    w('// Сгенерировано gen/gen_cpp_data.py. НЕ РЕДАКТИРОВАТЬ ВРУЧНУЮ.\n#include "checklist_data.h"\n\n')
    w('const char CD_POOL[] =\n')
    for line in esc_bytes(bytes(pool)):
        w(line + '\n')
    w(';\nconst uint32_t CD_POOL_SIZE = sizeof(CD_POOL);\n')
    w('const int CD_TOTAL = %d;\nconst int CD_NSUB = %d;\n\n' % (TOTAL, NSUB))

    w('const CDItem CD_ITEMS[] = {\n')
    for it in items_out:
        who = ("'%s'" % it['who']) if it['who'] else '0'
        head = '%.1ff,%.1ff,%.1ff,%.1ff' % (it['x'], it['y'], it['ux'], it['uy'])
        nums = [it['s_name'], it['s_ru'], it['s_grp'], it['s_desc'], it['s_info'], it['s_appear'],
                it['s_where'], it['s_warn'],
                it['s_desc_en'], it['s_info_en'], it['s_appear_en'], it['s_where_en'], it['s_warn_en'],
                it['id'], it['subs_first'], it['tabi'], it['flags'], it['approx'], it['subs_n'], it['ch']]
        w('  {%s,%s,(char)%s,{0,0,0}},\n' % (head, ','.join(str(v) for v in nums), who))
    w('};\n\n')

    w('const uint32_t CD_SUB_STR[] = {\n  ')
    w(', '.join(str(o) for o in sub_strings))
    w('\n};\n\n')
    w('const uint32_t CD_SUB_STR_EN[] = {\n  ')
    w(', '.join(str(o) for o in sub_strings_en))
    w('\n};\n\n')

    w('const CDTab CD_TABS[] = {\n')
    for tr in tab_rows:
        w('  {%d, %d, %d, %d, %d, %d},\n' % (tr['first_id'], tr['count'], tr['grp_first'], tr['grp_n'], tr['s_code'], tr['s_ru']))
    w('};\nconst int CD_NTABS = %d;\n\n' % len(tab_rows))

    w('const CDGroup CD_GROUPS[] = {\n')
    for a, b in groups_out:
        w('  {%d, %d},\n' % (a, b))
    w('};\n\n')

    def pairs(name, arr, nname):
        w('const CDPair %s[] = {\n' % name)
        for h, i in arr:
            w('  {0x%08Xu, %du},\n' % (int(h) & 0xFFFFFFFF, int(i)))
        w('};\nconst int %s = %d;\n\n' % (nname, len(arr)))

    pairs('CD_WKEYS', wkeys, 'CD_WKEYS_N')
    pairs('CD_CLO_KEYS', clo_keys, 'CD_CLO_KEYS_N')
    pairs('CD_DISC_A', disc_a, 'CD_DISC_A_N')
    pairs('CD_DISC_V', disc_v, 'CD_DISC_V_N')

    w('const CDCat CD_CATS[] = {\n')
    for h, sc, sr, se in cats_out:
        w('  {0x%08Xu, %d, %d, %d},\n' % (h, sc, sr, se))
    w('};\nconst int CD_CATS_N = %d;\n\n' % len(cats_out))

    w('const CDColItem CD_COLITEMS[] = {\n')
    for h, i, c in colitems:
        w('  {0x%08Xu, %du, %du, 0},\n' % (h, i, c))
    w('};\nconst int CD_COLITEMS_N = %d;\n\n' % len(colitems))

    w('const CDPoint CD_SHOPS[] = {\n')
    for s in shops:
        w('  {%.1ff, %.1ff},\n' % (float(s[0]), float(s[1])))
    w('};\nconst int CD_SHOPS_N = %d;\n' % len(shops))

    w('const int CD_VISIBLE_TOTAL = %d;\n' % VISIBLE_TOTAL)
    w('const CDDup CD_DUPMAP[] = {\n')
    for _dh, _dk in _dup_pairs:
        w('  {%du, %du},\n' % (_dh, _dk))
    w('};\nconst int CD_DUPMAP_N = %d;\n' % len(_dup_pairs))

print('OK: total=%d nsub=%d pool=%d bytes  tabs=%d groups=%d wkeys=%d clokeys=%d cats=%d colitems=%d disc_a=%d disc_v=%d shops=%d'
      % (TOTAL, NSUB, len(pool), len(tab_rows), len(groups_out), len(wkeys), len(clo_keys),
         len(cats_out), len(colitems), len(disc_a), len(disc_v), len(shops)))
if _missing_en:
    print('WARNING: no EN translation for %d strings, e.g.:' % len(_missing_en))
    for s in list(_missing_en)[:10]:
        print('   ', repr(s[:100]))
else:
    print('EN translations: all strings covered')
