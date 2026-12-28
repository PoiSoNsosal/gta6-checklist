#!/usr/bin/env node
// save_sync.js — мост «сейв GTA VI -> чек-лист VISE».
//
// Читает свежий story-сейв (ASAV/JSAV, движок SaveCore из gta6-save-editor),
// достаёт блок PlayerDiscoverables_2 (в нём лежат хеши изученных животных и
// отсканированных машин), Inventory_2 (чехлы/приманки), ScriptGameCompletion
// (записи о пройденных миссиях) и Challenges (3000010d — выполненные челленджи)
// и кладёт список id чек-листа в почтовый ящик VISE:
//   %LOCALAPPDATA%\VISE\custom_menu_cmd.json
// который мод читает через vise.menu.poll_cmd()
// (формат: SYNC1|a=1,2,3|v=4,5|c=6,7|m=8,9|h=3022,3023).
//
// Запуск:  node save_sync.js [--dry] [saves-папка]
'use strict';
const fs = require('fs');
const path = require('path');
const os = require('os');
const SaveCore = require('./savecore.js');

const HERE = __dirname;
const MAP = JSON.parse(fs.readFileSync(path.join(HERE, 'disc_map.json'), 'utf8'));
const INV_MAP = JSON.parse(fs.readFileSync(path.join(HERE, 'inv_map.json'), 'utf8'));
const BLOCK_DISCOVERABLES = 'dbf71c51'; // PlayerDiscoverables_2
const BLOCK_INVENTORY = 'd3f59a5e'; // Inventory_2 (чехлы телефона, приманки и пр.)
const BLOCK_COMPLETION = '5299e475'; // ScriptGameCompletion (записи о пройденных миссиях)
const BLOCK_CHALLENGES = '3000010d'; // Challenges (8 категорий × 10 челленджей: bool выполнен)
// mission_map.json: hex content-hash -> [id пунктов вкладки «Миссии»]
let MISSION_MAP = { by_hash: {} };
try { MISSION_MAP = JSON.parse(fs.readFileSync(path.join(HERE, 'mission_map.json'), 'utf8')); }
catch (e) { console.error('save_sync: mission_map.json не прочитан: ' + e.message); }
// challenge_map.json: hex joaat(stat.ItemId) -> id пункта вкладки «Испытания» (группы ch_*)
let CHALLENGE_MAP = { by_hash: {} };
try { CHALLENGE_MAP = JSON.parse(fs.readFileSync(path.join(HERE, 'challenge_map.json'), 'utf8')); }
catch (e) { console.error('save_sync: challenge_map.json не прочитан: ' + e.message); }

function collectNums(node, out) {
  if (typeof node === 'number') out.push(node);
  else if (Array.isArray(node)) { for (const x of node) collectNums(x, out); }
  else if (node && typeof node === 'object') { for (const k in node) collectNums(node[k], out); }
}

function saveDirs() {
  const out = [];
  const env = process.env;
  if (env.APPDATA) out.push(path.join(env.APPDATA, 'app.skuza.vodka', 'data', '7952987A', 'saves'));
  if (env.LOCALAPPDATA) out.push(path.join(env.LOCALAPPDATA, 'larp', 'data', '7952987A', 'saves'));
  out.push(path.join('D:', 'Games', 'vodka', 'data', '7952987A', 'saves'));
  out.push(path.join('D:', 'Games', 'LarpMoreBetter-0.8.1', 'data', '7952987A', 'saves'));
  return out.filter(p => { try { return fs.statSync(p).isDirectory(); } catch { return false; } });
}

function listContainers(savesDir) {
  const res = [];
  for (const slot of fs.readdirSync(savesDir)) {
    const sdir = path.join(savesDir, slot);
    let st; try { st = fs.statSync(sdir); } catch { continue; }
    if (!st.isDirectory()) continue;
    for (const udir of fs.readdirSync(sdir)) {
      const upath = path.join(sdir, udir);
      try { if (!fs.statSync(upath).isDirectory()) continue; } catch { continue; }
      for (const cont of fs.readdirSync(upath)) {
        const cdir = path.join(upath, cont);
        let vs; try { vs = fs.readdirSync(cdir).filter(x => /^v\d+$/.test(x)); } catch { continue; }
        if (!vs.length) continue;
        vs.sort((a, b) => parseInt(a.slice(1), 10) - parseInt(b.slice(1), 10));
        res.push({ cont, dir: path.join(cdir, vs[vs.length - 1]) });
      }
    }
  }
  return res;
}

function readBlobs(dir) {
  let asav = null, hdr = null;
  for (const f of fs.readdirSync(dir)) {
    const p = path.join(dir, f);
    let st; try { st = fs.statSync(p); } catch { continue; }
    if (!st.isFile() || st.size > 8 * 1024 * 1024) continue;
    const b = fs.readFileSync(p);
    if (b.length >= 0x170 && b.slice(0, 4).toString('latin1') === 'ASAV') asav = b;
    else if (b.length === 296) hdr = b;
  }
  return { asav, hdr };
}

function main(opts) {
  opts = opts || {};
  const args = process.argv.slice(2);
  const dry = opts.dry !== undefined ? opts.dry : args.includes('--dry');
  const argDir = opts.argDir !== undefined ? opts.argDir : args.find(a => !a.startsWith('--'));
  const dirs = argDir ? [argDir] : saveDirs();
  if (!dirs.length) { console.error('save_sync: папка saves не найдена'); process.exit(2); }

  const all = [];
  for (const d of dirs) for (const c of listContainers(d)) all.push(c);
  // дешёвая подпись: если набор контейнеров/версий не изменился — в watch-режиме не декодируем
  const sig = all.map(c => c.cont + ':' + path.basename(c.dir)).sort().join('|');
  if (opts.quiet && sig === lastSig) return;
  lastSig = sig;

  let best = null;
  for (const c of all) {
    const { asav, hdr } = readBlobs(c.dir);
    if (!asav) continue;
    const kind = asav.readUInt32LE(8);
    if (kind !== 1) continue; // story save
    const time = asav.readUInt32LE(0x20);
    if (!best || time > best.time) best = { ...c, asav, hdr, time };
  }
  if (!best) { console.error('save_sync: story-сейв не найден'); process.exit(2); }

  let c;
  try {
    c = SaveCore.openContainer(new Uint8Array(best.asav), best.hdr ? new Uint8Array(best.hdr) : undefined);
  } catch (e) {
    console.error('save_sync: не удалось открыть сейв: ' + e.message);
    process.exit(3);
  }
  const ent = c.jsav && c.jsav.entries.find(e => (e.hash >>> 0).toString(16).padStart(8, '0') === BLOCK_DISCOVERABLES);
  if (!ent) { console.error('save_sync: в сейве нет блока PlayerDiscoverables_2'); process.exit(3); }

  const doc = JSON.parse(ent.text);
  const outer = doc['$0x7a47cb05']['$0xdbf71c51']['$0x1b02caf4'] || [];
  const aIds = new Set(), vIds = new Set();
  let unknown = 0, total = 0;
  for (const g of outer) {
    const ids = (g['$0x872289a1'] && g['$0x872289a1']['$data']) || [];
    for (const h of ids) {
      total++;
      const hs = (h >>> 0).toString(16).padStart(8, '0');
      if (MAP.animals[hs] !== undefined) aIds.add(MAP.animals[hs]);
      else if (MAP.vehicles[hs] !== undefined) vIds.add(MAP.vehicles[hs]);
      else unknown++;
    }
  }
  const al = [...aIds].sort((x, y) => x - y), vl = [...vIds].sort((x, y) => x - y);

  // Inventory_2: купленные чехлы телефона / приманки / прочее из inv_map.json (хеш -> id чек-листа)
  const cIds = new Set();
  try {
    const ie = c.jsav && c.jsav.entries.find(e => (e.hash >>> 0).toString(16).padStart(8, '0') === BLOCK_INVENTORY);
    if (ie) {
      const nums = [];
      collectNums(JSON.parse(ie.text), nums);
      for (const n of nums) {
        const k = (n >>> 0).toString(16).padStart(8, '0');
        if (INV_MAP[k] !== undefined) cIds.add(INV_MAP[k]);
      }
    }
  } catch (e) { console.error('save_sync: Inventory_2: ' + e.message); }
  const cl = [...cIds].sort((x, y) => x - y);

  // ScriptGameCompletion (5299e475): записи {hash контента, type} — пройденные миссии
  // (type 1 — сюжетные, type 2 — побочные); hash -> id пункта «Миссии» через mission_map.json
  const mIds = new Set();
  let mRecs = 0, mKnown = 0;
  try {
    const ce = c.jsav && c.jsav.entries.find(e => (e.hash >>> 0).toString(16).padStart(8, '0') === BLOCK_COMPLETION);
    if (ce) {
      const doc2 = JSON.parse(ce.text);
      const list = ((((doc2['$0x24d043f2'] || {})['$0x5299e475'] || {})['$0x45a134ec'] || {})['$0x7ed0c5af']) || [];
      for (const e of list) {
        const raw = e && e['$0xea0ddfb4'] && e['$0xea0ddfb4']['$data'];
        if (!raw) continue;
        mRecs++;
        const hx = String(raw).replace(/^0x/i, '').toLowerCase().padStart(8, '0');
        const ids = (MISSION_MAP.by_hash || {})[hx];
        if (ids) { mKnown++; for (const id of ids) mIds.add(id); }
      }
    }
  } catch (e) { console.error('save_sync: ScriptGameCompletion: ' + e.message); }
  const ml = [...mIds].sort((x, y) => x - y);

  // Challenges (3000010d): $0x7a47cb05.$0x3000010d.$0x0d01aa6b = категории,
  // в каждой $0x272d68ad = [{ $0xb96168ee: {$data:"0x<hash>"}, $0x5b6d61b8: true|false }]
  // hash = joaat(stat.ItemId) из challenges.jsonl -> id пункта чек-листа (challenge_map.json)
  const hIds = new Set();
  let hTotal = 0, hKnown = 0, hDone = 0;
  try {
    const he = c.jsav && c.jsav.entries.find(e => (e.hash >>> 0).toString(16).padStart(8, '0') === BLOCK_CHALLENGES);
    if (he) {
      const doc3 = JSON.parse(he.text);
      const root = ((doc3['$0x7a47cb05'] || {})['$0x3000010d']) || {};
      const cats = root['$0x0d01aa6b'] || [];
      for (const cat of cats) {
        const arr = (cat && cat['$0x272d68ad']) || [];
        for (const it of arr) {
          const raw = it && it['$0xb96168ee'] && it['$0xb96168ee']['$data'];
          if (!raw) continue;
          hTotal++;
          const hx = String(raw).replace(/^0x/i, '').toLowerCase().padStart(8, '0');
          const id = (CHALLENGE_MAP.by_hash || {})[hx];
          if (id === undefined) continue;
          hKnown++;
          if (it['$0x5b6d61b8'] === true) { hDone++; hIds.add(id); }
        }
      }
    }
  } catch (e) { console.error('save_sync: Challenges: ' + e.message); }
  const hl = [...hIds].sort((x, y) => x - y);

  const payload = 'SYNC1|a=' + al.join(',') + '|v=' + vl.join(',') + '|c=' + cl.join(',') + '|m=' + ml.join(',') + '|h=' + hl.join(',');

  const outDir = path.join(process.env.LOCALAPPDATA || os.tmpdir(), 'VISE');
  const outFile = path.join(outDir, 'custom_menu_cmd.json');
  if (!dry) {
    fs.mkdirSync(outDir, { recursive: true });
    const tmp = outFile + '.tmp';
    fs.writeFileSync(tmp, payload, 'utf8');
    fs.renameSync(tmp, outFile);
  }
  const when = new Date(best.time * 1000).toISOString();
  if (opts.quiet && payload === lastPayload) return payload;
  lastPayload = payload;
  console.log(`save_sync: ${best.cont} ${path.basename(best.dir)} (${when})`);
  console.log(`  записей в PlayerDiscoverables_2: ${total} (животные ${al.length}, транспорт ${vl.length}, прочих ${unknown})`);
  console.log(`  покупок из Inventory_2: ${cl.length}`);
  console.log(`  миссий из ScriptGameCompletion: записей ${mRecs}, опознано ${mKnown}, пунктов чек-листа ${ml.length}`);
  console.log(`  челленджей из Challenges: записей ${hTotal}, опознано ${hKnown}, выполнено ${hDone}, пунктов ${hl.length}`);
  console.log(`  ${dry ? 'dry-run, не записано' : 'записано'}: ${outFile} (${payload.length} байт)`);
  return payload;
}

let lastPayload = null;
let lastSig = null;
const argv = process.argv.slice(2);
if (argv.includes('--watch')) {
  const every = 2000;
  console.log('save_sync: режим наблюдения (Ctrl+C — выход)');
  const tick = () => {
    try { main({ dry: false, quiet: true }); } catch (e) { console.error('save_sync: ' + e.message); }
  };
  tick();
  setInterval(tick, every);
} else {
  main();
}
