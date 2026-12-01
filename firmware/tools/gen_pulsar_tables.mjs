// PULSAR FM-1: writes firmware-src/firmware/src/pulsar_tables.h from the web version's own generator (ui/model.js and
// ui/families.js): the 13 styles and the 6 families, six patterns each (the families' named ones), and the 18 scenes
// of the Polaris community. The FM-1 plays these patterns hit for hit, as the web and the plug-in write them.
//   node firmware/tools/gen_pulsar_tables.mjs            (from the repository root)
// Layout on the FM-1 (pulsar.c): KIT A = part 1 (DRUM engine, lanes KICK SNARE CLAP HAT OPEN TOM RIM BELL),
// KIT B = part 2 (the layer: sub, ghosts, shaker, riser, fx, stab), BREAK A / B = parts 3 / 4 (SLICE engine).
import fs from 'fs'; import vm from 'vm'; import path from 'path'; import { fileURLToPath } from 'url';
const here = path.dirname(fileURLToPath(import.meta.url)), root = path.resolve(here, '../..');
const ctx = { console, Math, JSON, Object, Array, Uint8Array, Float32Array, Number, String, Date };
vm.createContext(ctx);
vm.runInContext('var ES = {};\n' + fs.readFileSync(root + '/ui/model.js', 'utf8') + '\n' + fs.readFileSync(root + '/ui/families.js', 'utf8') + `
var API = { generate, getStep, trkLen, trkSpeed, STYLES, FAMILIES, FAM_PATTERNS, FAM_LEVELS, famPatternBPM, RNG, FAM_COLOR };`, ctx);
const lab = fs.readFileSync(root + '/ui/lab.js', 'utf8');
const scenes = eval(lab.match(/const SCENE_DEFAULT = (\[[\s\S]*?\]\]);/)[1]);
const A = ctx.API;

// web track -> FM-1 lane (0..7 KIT A, 8..15 KIT B, 16 / 17 BREAK A / B)
const LANE_OF = [0, 1, 2, 3, 4, 16, 17, 6, 5, 7, 8, 13, 9, 11, 12, 10];
const CLASSIC = Object.keys(A.STYLES).filter(k => !A.STYLES[k].fam);
const STY = [...CLASSIC, ...A.FAMILIES];
const CLASSIC_PAT = [[101, .25], [211, .4], [307, .55], [401, .65], [503, .82], [613, .96]];   // seed, complexity
const LEVEL = c => c < .45 ? 0 : c < .8 ? 1 : 2;

const pats = [], extras = [];
function prob_class(p) { return p >= 85 ? 0 : p >= 63 ? 1 : p >= 38 ? 2 : 3; }
function rat_code(r) { return r <= 1 ? 0 : r === 2 ? 1 : r === 3 ? 2 : 3; }
function cond_code(c) { return [0, 3, 4, 3, 3, 6, 5, 5, 5, 6, 1, 2, 7, 0][c] || 0; }
function level(v) { return v <= 0 ? 0 : v < 50 ? 1 : v < 110 ? 2 : 3; }
// one pattern: the 16 web tracks unrolled over one bar of 16ths (odd lengths, 1/8, 1/32 kept), as the FM-1 stores it
function encode(b) {
  const lv = Array.from({ length: 16 }, () => [0, 0, 0, 0]), brk = [new Array(16).fill(0), new Array(16).fill(0)], x = [];
  for (let t = 0; t < 16; t++) {
    const L = A.trkLen(b, t), sp = A.trkSpeed(b, t), lane = LANE_OF[t];
    for (let s = 0; s < 16; s++) {
      let st = null, rat = 1;
      if (sp === 0) { if (s & 1) continue; st = A.getStep(b, t, (s >> 1) % L); }
      else if (sp === 2 || sp === 5) { const a = A.getStep(b, t, (2 * s) % L), c = A.getStep(b, t, (2 * s + 1) % L); st = a.vel ? a : c; if (a.vel && c.vel) rat = 2; }
      else st = A.getStep(b, t, s % L);
      if (!st || !st.vel) continue;
      rat = Math.max(rat, st.rat || 1);
      const attr = prob_class(st.prob) | rat_code(rat) << 2 | cond_code(st.cond) << 4;
      if (lane >= 16) {
        const sl = (st.slice === 255 ? (sp === 0 ? (s >> 1) % L : s % L) : st.slice) % 16;
        brk[lane - 16][s] = 0x80 | (st.vel >= 110 ? 0x40 : 0) | rat_code(rat) << 4 | sl;
        if (attr & 0x73) x.push(lane << 11 | s << 7 | (attr & 0x73));
      } else {
        const lvv = level(st.vel);
        lv[lane][s >> 2] |= lvv << ((s & 3) * 2);
        if (attr) x.push(lane << 11 | s << 7 | attr);
      }
    }
  }
  const x0 = extras.length; extras.push(...x);
  return { lv, brk, x0, nx: x.length };
}
const names = [], bpms = [], levels = [];
for (const sty of STY) {
  const S = A.STYLES[sty], row = [], nm = [], bp = [], lvl = [];
  for (let i = 0; i < 6; i++) {
    let b, bpm, name, c;
    if (S.fam) { const [n, seed, cc] = A.FAM_PATTERNS[sty][i]; c = cc; b = A.generate(sty, seed, c); bpm = A.famPatternBPM(sty, i); name = n; }
    else { const [seed, cc] = CLASSIC_PAT[i]; c = cc; b = A.generate(sty, seed, c); const r = A.RNG(seed * 7 + 3); bpm = Math.round(S.bpm[0] + r() * (S.bpm[1] - S.bpm[0])); name = 'PATTERN ' + (i + 1); }
    row.push(encode(b)); nm.push(name); bp.push(bpm); lvl.push(S.fam ? ['simple', 'complex', 'extreme'].indexOf(A.FAM_LEVELS[i]) : LEVEL(c));
  }
  pats.push(row); names.push(nm); bpms.push(bp); levels.push(lvl);
}
if (extras.length > 65535) throw new Error('too many extras');
const swing = STY.map(s => Math.round(A.STYLES[s].swing * 250));
const hex = c => { const n = parseInt(c.slice(1), 16); return `RGB(${n >> 16}, ${(n >> 8) & 255}, ${n & 255})`; };
const CLASSIC_COLOR = { 'BIG BEAT': '#ff7a3d', 'BRAINDANCE': '#b28cff', 'DRILL N BASS': '#46e0ff', 'JUNGLE': '#7dff6a', 'BREAKBEAT': '#ffb347',
  'ACID TECHNO': '#c1ff3a', 'ELECTRO': '#5ac8ff', 'BREAKCORE': '#ff3d5a', 'RAVE 92': '#ffd23d', 'TRIP HOP': '#c9a27a', 'HALFTIME': '#3dd6c6',
  'IDM GLITCH': '#e08cff', 'VINTAGE BOX': '#e8c07a' };
const color = STY.map(s => hex(A.STYLES[s].fam ? A.FAM_COLOR[s] : CLASSIC_COLOR[s] || '#c1ff3a'));
const q = s => JSON.stringify(s);
const L = [];
L.push('/* SPDX-License-Identifier: GPL-3.0-only */',
  '/* PULSAR FM-1: the web version\'s patterns (generated by firmware/tools/gen_pulsar_tables.mjs from ui/model.js and ui/families.js;',
  ' * do not edit). Each pattern is one bar of 16ths: per lane (0..7 KIT A, 8..15 KIT B) 2 bits a step (0 none, 1 ghost, 2 hit,',
  ' * 3 accent); the two breaks a byte a step (bit 7 on, bit 6 accent, bits 4..5 ratchet x1..x4, bits 0..3 the slice); the',
  ' * extras (PZ_X[x0 ..]) lane << 11 | step << 7 | cond << 4 | ratchet << 2 | chance (0 always, 1 75 %, 2 50 %, 3 25 %).',
  ' * cond: 0 none, 1 FILL, 2 NOT FILL, 3 1:2, 4 2:2, 5 1:4, 6 4:4, 7 FIRST */');
L.push(`#define PZ_NSTY ${STY.length}`, `#define PZ_NFAM ${A.FAMILIES.length}`, `#define PZ_NPAT 6`, `#define PZ_NCLASSIC ${CLASSIC.length}`);
L.push(`static const char *const PZ_STY_NAME[PZ_NSTY] = {${STY.map(q).join(', ')}};`);
L.push(`static const uint16_t PZ_STY_COLOR[PZ_NSTY] = {${color.join(', ')}};`);
L.push(`static const uint8_t PZ_STY_SWING[PZ_NSTY] = {${swing.join(', ')}};`);
L.push(`static const char *const PZ_PAT_NAME[PZ_NSTY][PZ_NPAT] = {\n${names.map(r => '    {' + r.map(q).join(', ') + '}').join(',\n')}};`);
L.push(`static const uint8_t PZ_PAT_BPM[PZ_NSTY][PZ_NPAT] = {${bpms.map(r => '{' + r.join(', ') + '}').join(', ')}};`);
L.push(`static const uint8_t PZ_PAT_LEVEL[PZ_NSTY][PZ_NPAT] = {${levels.map(r => '{' + r.join(', ') + '}').join(', ')}};`);
L.push('typedef struct { uint8_t lv[16][4]; uint8_t brk[2][16]; uint16_t x0; uint8_t nx, rsv; } pz_pat_t;');
L.push('static const pz_pat_t PZ_PAT[PZ_NSTY][PZ_NPAT] = {');
for (const row of pats) {
  L.push('  {');
  for (const p of row) L.push(`    {{${p.lv.map(l => '{' + l.join(',') + '}').join(',')}}, {{${p.brk[0].join(',')}}, {${p.brk[1].join(',')}}}, ${p.x0}, ${p.nx}, 0},`);
  L.push('  },');
}
L.push('};');
L.push(`static const uint16_t PZ_X[${Math.max(1, extras.length)}] = {`);
for (let i = 0; i < extras.length; i += 16) L.push('    ' + extras.slice(i, i + 16).join(', ') + ',');
L.push('};');
L.push(`#define PZ_NSCENE ${scenes.length}`);
L.push(`static const char *const PZ_SCENE_NAME[PZ_NSCENE] = {${scenes.map(s => q(s[0])).join(', ')}};`);
L.push(`static const uint8_t PZ_SCENE[PZ_NSCENE][3] = {${scenes.map(s => `{${STY.indexOf(s[1])}, ${s[2]}, ${Math.round(s[3] * 100)}}`).join(', ')}};   /* style, pattern, energy % */`);
const out = path.resolve(here, '../firmware-src/firmware/src/pulsar_tables.h');
fs.writeFileSync(out, L.join('\n') + '\n');
console.log(`pulsar tables: ${STY.length} styles x 6 patterns, ${extras.length} extras, ${scenes.length} scenes -> ${path.relative(root, out)}`);
