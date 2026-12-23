
// Save format core for the title's saves as VIctory stores them (blob 0 "Save Game Data", blob 1 "Save Game Header").
// Story saves: ASAV header (0x170) + white-box AES-256-CTR( PKCS#7( LZ4( JSAV index + JSON ) ) ) + 32-byte tag.
// Player / settings saves: ASAV header + plain payload. Needs WBSIGN (wbsign.js) for the story tag.
const SaveCore = (() => {
const AES = {"in": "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", "T": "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", "T_order": ["6be0", "6fe0", "73e0", "77e0", "7be0", "7fe0", "83e0", "87e0", "8be0", "8fe0", "93e0", "97e0", "9be0", "9fe0", "a3e0", "a7e0"], "ctx": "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"};
const b64 = s => { const t = atob(s), u = new Uint8Array(t.length); for (let i = 0; i < t.length; i++) u[i] = t.charCodeAt(i); return u; };
const u32 = (u, o) => (u[o] | u[o + 1] << 8 | u[o + 2] << 16 | u[o + 3] << 24) >>> 0;
const put32 = (u, o, v) => { u[o] = v; u[o + 1] = v >>> 8; u[o + 2] = v >>> 16; u[o + 3] = v >>> 24; };

// Jenkins one-at-a-time over signed bytes (the title sign-extends each byte), with a seed.
function joaat(u, seed = 0, a = 0, b = u.length) {
  let h = seed >>> 0;
  for (let i = a; i < b; i++) { h = (h + ((u[i] << 24) >> 24)) >>> 0; h = (h + (h << 10)) >>> 0; h = (h ^ (h >>> 6)) >>> 0; }
  h = (h + (h << 3)) >>> 0; h = (h ^ (h >>> 11)) >>> 0; return (h + (h << 15)) >>> 0;
}
// blob 1 +0xC: chained over its own fields (title 0x28d1930).
function headerHash(b1) {
  let h = joaat(b1, 0, 0x10, 0x18);
  for (const [a, b] of [[0x24, 0x124], [0x18, 0x1c], [0x1c, 0x20], [0x20, 0x24], [0x08, 0x0c]]) h = joaat(b1, h, a, b);
  return h;
}
// blob 0 +0x160: over the 0x170-byte header with the field zeroed, seeded (title 0x28d0410).
function asavSum(b0) { const h = b0.slice(0, 0x170); put32(h, 0x160, 0); return joaat(h, 0x4bf672ed); }

// White-box AES-256 block function (title 0x5646250) and CTR mode (0x5644da0), constant counter.
let IN = null, T = null, CTX = null;
function aesInit() {
  if (IN) return;
  const inp = b64(AES.in), t = b64(AES.T); CTX = b64(AES.ctx);
  IN = Array.from({ length: 16 }, (_, i) => inp.subarray(256 * i, 256 * i + 256));
  T = {}; AES.T_order.forEach((k, i) => { const d = new DataView(t.buffer, 1024 * i, 1024); T[k] = Uint32Array.from({ length: 256 }, (_, j) => d.getUint32(4 * j, true)); });
}
function block(x) {
  const rk = i => u32(CTX, 4 * i);
  const w = i => ((IN[i][x[i]] << 24) | (IN[i + 1][x[i + 1]] << 16) | (IN[i + 2][x[i + 2]] << 8) | IN[i + 3][x[i + 3]]) >>> 0;
  let s0 = (w(0) ^ rk(0)) >>> 0, s1 = (w(4) ^ rk(1)) >>> 0, s2 = (w(8) ^ rk(2)) >>> 0, s3 = (w(12) ^ rk(3)) >>> 0;
  const t = T;
  for (let r = 1; r < 14; r++) {
    const k = 4 * r;
    const n0 = (t['7fe0'][(s1 >>> 16) & 255] ^ t['93e0'][(s2 >>> 8) & 255] ^ t['6be0'][s0 >>> 24] ^ t['a7e0'][s3 & 255] ^ rk(k)) >>> 0;
    const n1 = (t['a3e0'][(s3 >>> 8) & 255] ^ t['8fe0'][(s2 >>> 16) & 255] ^ t['7be0'][s1 >>> 24] ^ t['77e0'][s0 & 255] ^ rk(k + 1)) >>> 0;
    const n2 = (t['9fe0'][(s3 >>> 16) & 255] ^ t['73e0'][(s0 >>> 8) & 255] ^ t['8be0'][s2 >>> 24] ^ t['87e0'][s1 & 255] ^ rk(k + 2)) >>> 0;
    const n3 = (t['83e0'][(s1 >>> 8) & 255] ^ t['6fe0'][(s0 >>> 16) & 255] ^ t['9be0'][s3 >>> 24] ^ t['97e0'][s2 & 255] ^ rk(k + 3)) >>> 0;
    s0 = n0; s1 = n1; s2 = n2; s3 = n3;
  }
  const o = (i, v) => CTX[0xf0 + 0x100 * i + v];
  return [o(0, s0 >>> 24), o(1, (s1 >>> 16) & 255), o(2, (s2 >>> 8) & 255), o(3, s3 & 255),
          o(4, s1 >>> 24), o(5, (s2 >>> 16) & 255), o(6, (s3 >>> 8) & 255), o(7, s0 & 255),
          o(8, s2 >>> 24), o(9, (s3 >>> 16) & 255), o(10, (s0 >>> 8) & 255), o(11, s1 & 255),
          o(12, s3 >>> 24), o(13, (s0 >>> 16) & 255), o(14, (s1 >>> 8) & 255), o(15, s2 & 255)];
}
// XORs the keystream into `data` in place (CTR: the same call encrypts and decrypts).
function ctr(data) {
  aesInit();
  const c = CTX.slice(0x10f0, 0x1100), width = CTX[0x1100];
  for (let o = 0; o < data.length; o += 16) {
    const k = block(c);
    for (let i = 0; i < 16 && o + i < data.length; i++) data[o + i] ^= k[i];
    for (let i = 15; i >= 16 - width; i--) { c[i] = (c[i] + 1) & 255; if (c[i]) break; }
  }
  return data;
}

// LZ4 block format.
function lz4Decompress(src, size) {
  const out = new Uint8Array(size); let i = 0, o = 0;
  while (i < src.length) {
    const t = src[i++]; let n = t >> 4;
    if (n === 15) { let x; do { x = src[i++]; n += x; } while (x === 255); }
    out.set(src.subarray(i, i + n), o); i += n; o += n;
    if (i >= src.length) break;
    const off = src[i] | src[i + 1] << 8; i += 2;
    let m = (t & 15) + 4;
    if ((t & 15) === 15) { let x; do { x = src[i++]; m += x; } while (x === 255); }
    if (!off || off > o) throw new Error('LZ4: bad match offset');
    for (let k = 0; k < m; k++, o++) out[o] = out[o - off];
  }
  if (o !== size) throw new Error(`LZ4: ${o} bytes, the header says ${size}`);
  return out;
}
function lz4Compress(src) {
  const n = src.length, out = new Uint8Array(n + Math.ceil(n / 255) + 16); let o = 0;
  const tab = new Int32Array(1 << 16).fill(-1);
  const r32 = i => (src[i] | src[i + 1] << 8 | src[i + 2] << 16 | src[i + 3] << 24) >>> 0;
  const len = (v) => { while (v >= 255) { out[o++] = 255; v -= 255; } out[o++] = v; };
  const emit = (a, b, off, ml) => {
    const lit = b - a, tok = o++;
    out[tok] = (Math.min(lit, 15) << 4) | (ml === null ? 0 : Math.min(ml - 4, 15));
    if (lit >= 15) len(lit - 15);
    out.set(src.subarray(a, b), o); o += lit;
    if (ml === null) return;
    out[o++] = off & 255; out[o++] = off >>> 8;
    if (ml - 4 >= 15) len(ml - 4 - 15);
  };
  let anchor = 0, i = 0;
  const mflimit = n - 12, mlimit = n - 5;
  while (i < mflimit) {
    const v = r32(i), h = Math.imul(v, 2654435761) >>> 16, ref = tab[h]; tab[h] = i;
    if (ref >= 0 && i - ref < 65536 && r32(ref) === v) {
      let m = 4; while (i + m < mlimit && src[ref + m] === src[i + m]) m++;
      emit(anchor, i, i - ref, m); i += m; anchor = i;
    } else i++;
  }
  emit(anchor, n, 0, null);
  return out.slice(0, o);
}

// JSAV: "JSAV", version, code-block count, script-block count, then (hash, flag, 0, offset, size) per block,
// then one JSON document whose blocks those entries point at. Kept as blocks + the text between them, so an
// unedited document rebuilds byte for byte.
const td = new TextDecoder(), te = new TextEncoder();
function parseJsav(raw) {
  if (td.decode(raw.subarray(0, 4)) !== 'JSAV') throw new Error('not a JSAV document');
  const ver = u32(raw, 4), ncode = u32(raw, 8), nscript = u32(raw, 12), n = ncode + nscript;
  const entries = [];
  for (let k = 0; k < n; k++) {
    const o = 16 + 20 * k;
    entries.push({ hash: u32(raw, o), flag: u32(raw, o + 4), z: u32(raw, o + 8), off: u32(raw, o + 12), size: u32(raw, o + 16) });
  }
  const order = entries.map((e, k) => k).sort((a, b) => entries[a].off - entries[b].off);
  const head = 16 + 20 * n;
  let end = raw.length; while (end > head && raw[end - 1] === 0) end--;
  const gaps = []; let at = head;
  for (const k of order) {
    const e = entries[k];
    if (e.off < at) throw new Error('JSAV: blocks overlap');
    gaps.push(td.decode(raw.subarray(at, e.off)));
    e.text = td.decode(raw.subarray(e.off, e.off + e.size)); at = e.off + e.size;
  }
  gaps.push(td.decode(raw.subarray(at, end)));
  return { ver, ncode, nscript, entries, order, gaps };
}
function buildJsav(doc) {
  const n = doc.entries.length, head = 16 + 20 * n;
  const parts = [], offs = new Array(n); let at = head;
  doc.order.forEach((k, j) => {
    const g = te.encode(doc.gaps[j]); parts.push(g); at += g.length;
    const t = te.encode(doc.entries[k].text); offs[k] = [at, t.length]; parts.push(t); at += t.length;
  });
  const tail = te.encode(doc.gaps[n]); parts.push(tail); at += tail.length;
  // The game ends the text with a zero byte and then pads past the next multiple of 16: a text ending one byte short
  // of a multiple gets 17 zeros (seen in three of its saves), never 1. So there is always at least one zero.
  const total = (Math.floor((at + 1) / 16) + 1) * 16, out = new Uint8Array(total);
  out.set(te.encode('JSAV')); put32(out, 4, doc.ver); put32(out, 8, doc.ncode); put32(out, 12, doc.nscript);
  doc.entries.forEach((e, k) => { const o = 16 + 20 * k; put32(out, o, e.hash); put32(out, o + 4, e.flag); put32(out, o + 8, e.z); put32(out, o + 12, offs[k][0]); put32(out, o + 16, offs[k][1]); });
  let o = head; for (const p of parts) { out.set(p, o); o += p.length; }
  return out;
}

// A container: blob 0 and blob 1 as read from `vN\0` and `vN\1`.
const KIND = { 1: 'story', 2: 'settings', 3: 'player' };
const utf16 = (u, a, b) => { let s = ''; for (let i = a; i + 1 < b; i += 2) { const c = u[i] | u[i + 1] << 8; if (!c) break; s += String.fromCharCode(c); } return s; };
function openContainer(b0, b1) {
  // A PlayStation save image (sdimg_*) is a Sony PFS image, magic 20130315 at +8, sealed with the console's own key.
  if (b0.length >= 16 && u32(b0, 8) === 20130315 && !u32(b0, 12)) throw new Error("this is an encrypted PlayStation save image (sdimg_…). It's locked to the console that made it, so it can't be opened here. The editor reads the Xbox build's saves that larp, VODKA and VIctory write");
  if (td.decode(b0.subarray(0, 4)) !== 'ASAV') throw new Error('blob 0 is not an ASAV save');
  if (u32(b0, 0x160) !== asavSum(b0)) throw new Error('blob 0 header checksum does not match');
  if (b1 && (u32(b1, 8) !== joaat(b0) || u32(b1, 0xc) !== headerHash(b1))) throw new Error('blob 1 does not match blob 0');
  const kind = KIND[u32(b0, 8)] || 'unknown';
  const c = { kind, b0, b1, label: utf16(b0, 0x28, 0x128), slot: td.decode(b0.subarray(0x128, 0x150)).replace(/\0.*$/s, '') };
  if (u32(b0, 0x0c) & 2) {
    const plen = u32(b0, 0x18) - 0x170, rlen = u32(b0, 0x1c) - 0x170;
    const payload = ctr(b0.slice(0x170, b0.length - 32));
    c.raw = lz4Decompress(payload.subarray(0, plen), rlen);
    c.jsav = parseJsav(c.raw);
  } else {
    c.raw = b0.slice(0x170);
  }
  return c;
}
// Rebuilds blob 0 and blob 1 from c.jsav (story) or c.raw (others), updating every size, checksum and the tag. Optional:
// c.newLabel, c.newCompletion (+0x158), c.newMenuWord (+0x154, the load menu's word; blob 1 +0x18), c.newTime (Unix seconds
// at +0x20, blob 1 +0x10: at start the game opens the story save with the newest time).
function writeLabel(u, at, s) { u.fill(0, at, at + 0x100); for (let i = 0; i < Math.min(s.length, 127); i++) { const ch = s.charCodeAt(i); u[at + 2 * i] = ch & 255; u[at + 2 * i + 1] = ch >> 8; } }
function buildContainer(c) {
  const hdr = c.b0.slice(0, 0x170);
  if (c.newLabel !== undefined) writeLabel(hdr, 0x28, c.newLabel);
  if (c.newCompletion !== undefined) new DataView(hdr.buffer, hdr.byteOffset).setFloat32(0x158, c.newCompletion, true);
  if (c.newMenuWord !== undefined) put32(hdr, 0x154, c.newMenuWord);
  if (c.newTime !== undefined) put32(hdr, 0x20, c.newTime);
  let b0;
  if (u32(hdr, 0x0c) & 2) {
    const raw = buildJsav(c.jsav), packed = lz4Compress(raw);
    const pad = 16 - (packed.length % 16), body = new Uint8Array(packed.length + pad);
    body.set(packed); body.fill(pad, packed.length);
    b0 = new Uint8Array(0x170 + body.length + 32);
    put32(hdr, 0x18, 0x170 + packed.length); put32(hdr, 0x1c, 0x170 + raw.length); put32(hdr, 0x168, b0.length);
    b0.set(hdr); b0.set(ctr(body), 0x170);
    put32(b0, 0x160, asavSum(b0));
    if (typeof WBSIGN === 'undefined') throw new Error('the signer is not loaded');
    b0.set(WBSIGN.sign(b0.subarray(0, b0.length - 32)), b0.length - 32);
  } else {
    b0 = new Uint8Array(0x170 + c.raw.length);
    put32(hdr, 0x1c, b0.length); put32(hdr, 0x168, b0.length);
    b0.set(hdr); b0.set(c.raw, 0x170);
    put32(b0, 0x160, asavSum(b0));
  }
  const b1 = c.b1.slice();
  if (c.newLabel !== undefined) writeLabel(b1, 0x24, c.newLabel);
  if (c.newMenuWord !== undefined) put32(b1, 0x18, c.newMenuWord);
  if (c.newTime !== undefined) put32(b1, 0x10, c.newTime);
  put32(b1, 4, b0.length); put32(b1, 0x1c, u32(b0, 0x18)); put32(b1, 0x20, u32(b0, 0x1c));
  put32(b1, 8, joaat(b0)); put32(b1, 0xc, headerHash(b1));
  return { b0, b1 };
}

// Zip: read stored/deflated entries, write stored ones (VIctory's IMPORT SAVE reads both).
const CRC = (() => { const t = new Uint32Array(256); for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; t[n] = c >>> 0; } return t; })();
function crc32(u) { let c = 0xffffffff; for (let i = 0; i < u.length; i++) c = CRC[(c ^ u[i]) & 255] ^ (c >>> 8); return (c ^ 0xffffffff) >>> 0; }
async function inflateRaw(u) {
  const s = new Blob([u]).stream().pipeThrough(new DecompressionStream('deflate-raw'));
  return new Uint8Array(await new Response(s).arrayBuffer());
}
async function readZip(u) {
  const dv = new DataView(u.buffer, u.byteOffset, u.byteLength);
  let e = u.length - 22; while (e >= 0 && dv.getUint32(e, true) !== 0x06054b50) e--;
  if (e < 0) throw new Error('not a zip file');
  const count = dv.getUint16(e + 10, true); let p = dv.getUint32(e + 16, true);
  const files = new Map();
  for (let k = 0; k < count; k++) {
    if (dv.getUint32(p, true) !== 0x02014b50) throw new Error('zip directory is damaged');
    const method = dv.getUint16(p + 10, true), csize = dv.getUint32(p + 20, true), nlen = dv.getUint16(p + 28, true);
    const xlen = dv.getUint16(p + 30, true), clen = dv.getUint16(p + 32, true), lo = dv.getUint32(p + 42, true);
    const name = td.decode(u.subarray(p + 46, p + 46 + nlen)).replace(/\\/g, '/');
    const start = lo + 30 + dv.getUint16(lo + 26, true) + dv.getUint16(lo + 28, true);
    const body = u.subarray(start, start + csize);
    if (!name.endsWith('/')) files.set(name, method === 0 ? body.slice() : method === 8 ? await inflateRaw(body) : null);
    p += 46 + nlen + xlen + clen;
  }
  return files;
}
function writeZip(files) {
  const parts = [], dir = []; let off = 0;
  const d = new Date(), time = (d.getHours() << 11) | (d.getMinutes() << 5) | (d.getSeconds() >> 1);
  const date = ((d.getFullYear() - 1980) << 9) | ((d.getMonth() + 1) << 5) | d.getDate();
  for (const [name, data] of files) {
    const n = te.encode(name), crc = crc32(data), h = new Uint8Array(30 + n.length), v = new DataView(h.buffer);
    v.setUint32(0, 0x04034b50, true); v.setUint16(4, 20, true); v.setUint16(10, time, true); v.setUint16(12, date, true);
    v.setUint32(14, crc, true); v.setUint32(18, data.length, true); v.setUint32(22, data.length, true); v.setUint16(26, n.length, true);
    h.set(n, 30); parts.push(h, data);
    const c = new Uint8Array(46 + n.length), w = new DataView(c.buffer);
    w.setUint32(0, 0x02014b50, true); w.setUint16(4, 20, true); w.setUint16(6, 20, true); w.setUint16(12, time, true); w.setUint16(14, date, true);
    w.setUint32(16, crc, true); w.setUint32(20, data.length, true); w.setUint32(24, data.length, true); w.setUint16(28, n.length, true); w.setUint32(42, off, true);
    c.set(n, 46); dir.push(c);
    off += h.length + data.length;
  }
  const dsize = dir.reduce((s, c) => s + c.length, 0), end = new Uint8Array(22), v = new DataView(end.buffer);
  v.setUint32(0, 0x06054b50, true); v.setUint16(8, files.size, true); v.setUint16(10, files.size, true); v.setUint32(12, dsize, true); v.setUint32(16, off, true);
  return new Blob([...parts, ...dir, end]);
}

return { joaat, headerHash, asavSum, ctr, lz4Decompress, lz4Compress, parseJsav, buildJsav, openContainer, buildContainer, readZip, writeZip, crc32 };
})();
if (typeof module !== 'undefined') module.exports = SaveCore;

