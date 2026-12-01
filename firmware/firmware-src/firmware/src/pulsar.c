/* SPDX-License-Identifier: GPL-3.0-only
 * PULSAR for the M-VAVE FM-1 · a drum machine for broken beats (DARK FUNK DURCAL DESIGN · BUILT AT POLARIS SOUND LAB · MÉRIDA,
 * YUCATÁN, MÉXICO), on Felucca 1.8.2's drivers (Hügelton Instruments): the keys, knobs, buttons, screen, audio, flash, USB, the
 * sequencer, the DRUM and SLICE engines and the FX layer are Felucca's; what is seen and played is PULSAR's own: its screen
 * replaces Felucca's pages (main.c calls pz_input, pz_poll, pz_draw and pz_leds instead of ui_input, ui_draw and ui_leds).
 *
 * The four parts: KIT A (part 1, DRUM: KICK SNARE CLAP HAT OPEN TOM RIM BELL), KIT B (part 2, DRUM: the layer: sub, ghosts,
 * shaker, riser, fx, stab), BREAK A and BREAK B (parts 3 and 4, SLICE: real CC0 breaks, 16 slices a bar). The patterns are the
 * web version's (pulsar_tables.h, written by its own generator): 13 styles, the 6 families of PULSAR 3, 6 patterns each, and
 * the 18 scenes of the Polaris community. A pattern lives here (pz.base) with what the web keeps per hit: its level (ghost,
 * hit, accent), chance, ratchet and condition; each bar is written into Felucca's steps just before it plays (pz_render), so
 * every bar rolls its own chances, fills, rolls, density and chaos, and a hit's chance is its own (not its step's).
 *
 *   PRESETS    STYLE (19) and the 18 SCENES        OCT+  GENERATE (the next pattern; then mutations)   OCT-  VARY
 *   ALGORITHM  KIT (the style's, or 9 more)        ARP   SCENE A GROOVE / B VARIATION / C BREAKDOWN / D PEAK (on the bar)
 *   SELECT     TEMPO                               SEQ   AUTO: the arrangement plays by itself (intro .. drop .. peak)
 *   SCL ENV LFO GLO   the knob pages GROOVE KIT BREAK MIX (K1..K4)            REC   record the pads    FX  TAP TEMPO
 *   SAVE  UNDO (and REDO)   EDIT  English / Español   HOME  the controls and the credits   PLAY  play / stop
 *   Black keys 1..8 (F#3 .. A#4): the pads, KIT A's lanes (Felucca's DRUM grid: played in the audio interrupt)
 *   White keys 1..8 (F3 .. F4): MUTE  KICK SNARE CLAP HATS PERC LAYER BREAK-A BREAK-B
 *   White keys 9..16 (G4 .. G5) and black 9..11 (C#5 D#5 F#5): the tricks STUTTER ROLL DRILL REVERSE TAPE FILTER DUB FILL
 *     CRUSH WARP DROP (a tap latches, a hold is momentary): Felucca's FX layer (perform.c) through an_live_fx, CRUSH its macro.
 * What it remembers: the parts' sounds and the last bar are Felucca's (its autosave); the style, pattern, kit, scene and knobs
 * are kept in KIT A's unused FM operator parameters (pz_keep / pz_recover), so a power-on comes back as it was.
 * Integer maths, bounded loops; the steps are written in the main loop with the audio interrupt held off for each one. */
#include "pulsar_tables.h"

#define PZ_ENG_SLICE (13u)                    /* SLICE (FELUCCA_SLICE: always built here) */
#define PZ_MARK 83                            /* trk[0].p[PZ_KEEP]: "the values after it are PULSAR's" */
#define PZ_KEEP P_FM1_ATK                     /* 20 values 0..127: DRUM does not read the FM operators' */
#define PZ_NLANE 18u                          /* 0..7 KIT A, 8..15 KIT B, 16 / 17 BREAK A / B */
#define PZ_NKIT 10u
#define PZ_NBRK 6u                            /* FUNKY RIOT BIG (built in), USR1..3 (your own, sent with the editor) */
#define PZ_NBUILTIN 3u
#define PZ_NENTRY (PZ_NSTY + PZ_NSCENE)       /* PRESETS: the styles, then the scenes */
enum { PZ_GROOVE, PZ_KITP, PZ_BREAKP, PZ_MIX };
enum { TR_STUT, TR_ROLL, TR_DRILL, TR_REV, TR_TAPE, TR_FILTER, TR_DUB, TR_FILL, TR_CRUSH, TR_WARP, TR_DROP, PZ_NTRICK };
static const char *const PZ_TRICK[PZ_NTRICK] = {"STUTTER", "ROLL", "DRILL", "REVERSE", "TAPE", "FILTER", "DUB", "FILL", "CRUSH", "WARP", "DROP"};
static const char *const PZ_TRICK_S[PZ_NTRICK] = {"STU", "ROL", "DRL", "REV", "TAP", "FLT", "DUB", "FIL", "CRU", "WRP", "DRP"};
static const char *const PZ_MUTE[8] = {"KICK", "SNARE", "CLAP", "HATS", "PERC", "LAYER", "BREAK A", "BREAK B"};
static const char *const PZ_SCENE_L[4] = {"GROOVE", "VARIATION", "BREAKDOWN", "PEAK"};
static const char *const PZ_PAGE[4] = {"GROOVE", "KIT", "BREAK", "MIX"};
static const char *const PZ_KNOB[4][4] = {{"SWING", "DENSITY", "ROLLS", "CHAOS"}, {"TUNE", "DECAY", "SNAP", "DRIVE"},
                                          {"PITCH", "DECAY", "TONE", "BREAK"}, {"DRUMS", "BREAKS", "SPACE", "PUMP"}};
static const char *const PZ_BRK_NAME[PZ_NBRK] = {"FUNKY", "RIOT", "BIG", "USR1", "USR2", "USR3"};
static const uint8_t PZ_BRK_SRC[PZ_NBRK] = {0, 5, 6, 1, 2, 3};    /* eng_slice.c SRC: BREAK (FUNKY), RIOT, BIG, USR1..3 */
static const uint8_t PZ_BRK_BPM[PZ_NBRK] = {101, 136, 120, 0, 0, 0}; /* (0: not known: PITCH only, no AUTO) */
static const char *const PZ_LEVEL_NAME[3] = {"SIMPLE", "COMPLEX", "EXTREME"};
/* the kits: KIT A's kit and kick, KIT B's kit, A's TUNE DECAY SNAP DRIVE (64 = as designed), the breaks */
typedef struct { const char *name; uint8_t ka, kick, kb, tune, dec, snap, drv, ba, bb; } pz_kit_t;
static const pz_kit_t PZ_KITS[PZ_NKIT] = {
    {"STYLE", 0, 0, 0, 64, 64, 64, 0, 0, 1},
    {"BOOM 80", DK_80, 1, DK_DEEP, 60, 84, 60, 10, 0, 1}, {"RAVE 10", DK_10, 0, DK_80, 66, 60, 70, 30, 1, 2},
    {"TICK 66", DK_66, 0, DK_TIGHT, 70, 48, 76, 0, 0, 2}, {"PUNCH 55", DK_55, 0, DK_PERC, 64, 58, 72, 18, 2, 0},
    {"DISCO 77", DK_77, 1, DK_PERC, 64, 66, 60, 8, 0, 2}, {"DEEP", DK_DEEP, 1, DK_80, 58, 80, 56, 12, 1, 0},
    {"TIGHT", DK_TIGHT, 0, DK_66, 70, 44, 80, 6, 2, 1}, {"PERC", DK_PERC, 0, DK_STD, 64, 64, 64, 0, 0, 2},
    {"STUDIO", DK_STD, 0, DK_DEEP, 64, 64, 64, 0, 2, 0},
};
/* each style's own kit (KIT = STYLE): A, kick, B, tune, decay, snap, drive, break A, break B; then PUMP and SPACE */
static const uint8_t PZ_STY_KIT[PZ_NSTY][11] = {
    {DK_10, 0, DK_DEEP, 62, 64, 70, 40, 2, 0, 0, 30},          /* BIG BEAT */
    {DK_66, 0, DK_TIGHT, 68, 52, 74, 0, 0, 1, 0, 34},          /* BRAINDANCE */
    {DK_TIGHT, 0, DK_DEEP, 66, 50, 78, 10, 1, 0, 0, 24},       /* DRILL N BASS */
    {DK_80, 1, DK_DEEP, 62, 70, 66, 8, 0, 1, 0, 28},           /* JUNGLE */
    {DK_10, 0, DK_PERC, 64, 62, 68, 16, 0, 2, 0, 26},          /* BREAKBEAT */
    {DK_10, 0, DK_80, 62, 66, 64, 26, 1, 2, 20, 20},           /* ACID TECHNO */
    {DK_80, 1, DK_55, 64, 72, 60, 6, 2, 0, 0, 30},             /* ELECTRO */
    {DK_10, 0, DK_TIGHT, 66, 52, 80, 70, 1, 0, 0, 18},         /* BREAKCORE */
    {DK_10, 0, DK_80, 64, 60, 72, 24, 1, 0, 10, 26},           /* RAVE 92 */
    {DK_77, 1, DK_PERC, 56, 74, 50, 10, 0, 2, 0, 48},          /* TRIP HOP */
    {DK_TIGHT, 0, DK_DEEP, 64, 56, 74, 8, 1, 0, 0, 30},        /* HALFTIME */
    {DK_66, 0, DK_PERC, 72, 40, 80, 0, 0, 2, 0, 44},           /* IDM GLITCH */
    {DK_STD, 0, DK_PERC, 64, 60, 60, 0, 0, 2, 0, 30},          /* VINTAGE BOX */
    {DK_66, 0, DK_TIGHT, 70, 46, 76, 0, 0, 1, 0, 40},          /* FRACTAL RHYTHM */
    {DK_TIGHT, 0, DK_DEEP, 66, 50, 78, 12, 1, 0, 14, 22},      /* HYPERBREAK */
    {DK_10, 0, DK_DEEP, 62, 66, 68, 34, 2, 0, 10, 30},         /* CHEMICAL PRESSURE */
    {DK_10, 0, DK_80, 64, 58, 76, 44, 1, 2, 10, 24},           /* RIOT MACHINE */
    {DK_10, 1, DK_PERC, 64, 62, 62, 12, 0, 2, 60, 26},         /* ROBOT DISCO */
    {DK_80, 0, DK_DEEP, 60, 64, 70, 40, 1, 0, 50, 22},         /* DIRTY VOLTAGE */
};
/* AUTO: the arrangement (scene, bars), from bar 0; then it goes round from GROOVE */
static const struct { uint8_t scene, bars; const char *name; } PZ_ARR[] = {
    {2, 4, "INTRO"}, {0, 8, "GROOVE"}, {1, 8, "VARIATION"}, {2, 4, "BREAKDOWN"}, {2, 4, "BUILD"}, {3, 8, "DROP"},
    {1, 8, "VARIATION"}, {3, 8, "PEAK"},
};
#define PZ_NARR (sizeof PZ_ARR / sizeof PZ_ARR[0])
#define PZ_ARR_BUILD 4u

/* a pattern as PULSAR keeps it: per lane and step the level (0..3) and the extras (chance | ratchet << 2 | cond << 4); the
 * breaks' bytes (bit 7 on, bit 6 accent, bits 4..5 ratchet, 0..3 the slice) */
typedef struct {
    uint8_t lv[16][16];
    uint8_t bk[2][16];
    uint8_t xa[PZ_NLANE][16];
} pz_pat_ram_t;
/* the bar being written: its pattern, fill, and the knobs' offsets of its scene / section */
typedef struct { const pz_pat_ram_t *p; uint8_t fill, build; int8_t dens, rolls; } pz_ctx_t;

static pz_pat_ram_t pz_base, pz_undo, pz_play, pz_next;
static struct {
    uint8_t entry, sty, pat, kit, scene, qscene, page, info, booted, mine, rec, autom, has_undo, brk;
    uint8_t swing, dens, rolls, chaos, pitch, space, pump, drums, breaks;   /* the knobs (pitch: 64 = AUTO) */
    uint16_t gen, mutes, latched, held_tr, energy;
    uint32_t bar, sect, sect_bar, epoch, rnd, sig, hot_ms, hot_what, tap_ms[4], ntap, tr_ms[PZ_NTRICK], keys;
    int32_t last_idx;
    uint8_t slot_ep[16], slot_bar[16];
    uint8_t qnext;                            /* pz_next holds the next bar's pattern */
    uint8_t flash[16];                        /* the pads' and lanes' flashes on the screen */
    uint8_t star_ph;
    uint8_t mem, slot, midi_out, lp_pend;                      /* MEMORY open, its slot; MIDI OUT; long presses pending */
    uint32_t lp_ms[2];
    uint16_t motion[16];                                       /* the tricks REC wrote, per step (played with the pattern) */
} pz = {0};

static uint32_t pz_rand(void) { pz.rnd = pz.rnd * 1664525u + 1013904223u; return pz.rnd >> 8; }
static uint32_t pz_pct(uint32_t pct) { return pz_rand() % 100u < pct; }
static void pz_hot(uint32_t what) { pz.hot_ms = fm1_ms | 1u; pz.hot_what = what; pz.sig = ~0u; }
static void pz_dirty(void) { pz.epoch++; }

/* ------------------------------------------------------------------ the patterns --- */
static void pz_load(uint32_t sty, uint32_t pat)                  /* one of the web's patterns into the base */
{
    const pz_pat_t *t = &PZ_PAT[sty % PZ_NSTY][pat % PZ_NPAT];
    uint32_t l, s, i;
    memset(&pz_base, 0, sizeof pz_base);
    for (l = 0; l < 16u; l++)
        for (s = 0; s < 16u; s++)
            pz_base.lv[l][s] = (uint8_t)((t->lv[l][s >> 2] >> ((s & 3u) * 2u)) & 3u);
    for (l = 0; l < 2u; l++)
        for (s = 0; s < 16u; s++)
            pz_base.bk[l][s] = t->brk[l][s];
    for (i = 0; i < t->nx && t->x0 + i < sizeof PZ_X / sizeof PZ_X[0]; i++) {
        const uint16_t x = PZ_X[t->x0 + i];
        const uint32_t lane = x >> 11, step = (x >> 7) & 15u;
        if (lane < PZ_NLANE)
            pz_base.xa[lane][step] = (uint8_t)(x & 127u);
    }
}
static int pz_on(const pz_pat_ram_t *p, uint32_t l, uint32_t s) { return l < 16u ? p->lv[l][s] != 0u : (p->bk[l - 16u][s] & 0x80u) != 0u; }
static void pz_clear_hit(pz_pat_ram_t *p, uint32_t l, uint32_t s)
{
    if (l < 16u) p->lv[l][s] = 0; else p->bk[l - 16u][s] = 0;
    p->xa[l][s] = 0;
}
static void pz_set_rat(pz_pat_ram_t *p, uint32_t l, uint32_t s, uint32_t r)   /* r 0..3: x1..x4 */
{
    if (l < 16u) p->xa[l][s] = (uint8_t)((p->xa[l][s] & ~0x0Cu) | (r & 3u) << 2);
    else p->bk[l - 16u][s] = (uint8_t)((p->bk[l - 16u][s] & ~0x30u) | (r & 3u) << 4);
}
/* VARY (the web's vary(): a drummer playing it again): kick and snare of KIT A stay; hits go, slices move, rolls come, a hit
 * echoes into the step after */
static void pz_vary(pz_pat_ram_t *p, uint32_t seed, uint32_t amt)   /* amt 0..100 */
{
    const uint32_t keep = pz.rnd;
    uint32_t l, s;
    pz.rnd = seed * 2654435761u + 0x9E3779B9u;
    for (l = 0; l < PZ_NLANE; l++)
        for (s = 0; s < 16u; s++) {
            const int on = pz_on(p, l, s);
            if (on && l > 1u && pz_pct(amt / 4u)) { pz_clear_hit(p, l, s); continue; }
            if (on && l >= 16u && pz_pct(amt * 4u / 10u)) p->bk[l - 16u][s] = (uint8_t)((p->bk[l - 16u][s] & 0xF0u) | (pz_rand() & 15u));
            if (on && pz_pct(amt * 12u / 100u)) pz_set_rat(p, l, s, 1u + pz_rand() % 3u);
            if (!on && l > 1u && pz_pct(amt * 6u / 100u)) {
                const uint32_t q = (s + 15u) & 15u;
                if (pz_on(p, l, q)) {
                    if (l < 16u) p->lv[l][s] = (uint8_t)(p->lv[l][q] > 1u ? p->lv[l][q] - 1u : 1u);
                    else p->bk[l - 16u][s] = (uint8_t)(0x80u | ((p->bk[l - 16u][q] + 1u) & 15u));
                }
            }
        }
    pz.rnd = keep;
}
/* the scenes: A as it is, B a variation, C the breakdown (no kick, no sub, no claps), D the peak (a lighter variation; the
 * render adds density and rolls) */
static void pz_scene_of(pz_pat_ram_t *out, uint32_t scene)
{
    uint32_t s;
    *out = pz_base;
    if (scene == 1u) pz_vary(out, 1000u + pz.gen * 7u + pz.pat, 50u);
    else if (scene == 3u) pz_vary(out, 2000u + pz.gen * 7u + pz.pat, 30u);
    else if (scene == 2u)
        for (s = 0; s < 16u; s++) {
            pz_clear_hit(out, 0, s); pz_clear_hit(out, 8, s); pz_clear_hit(out, 2, s); pz_clear_hit(out, 10, s);
            if (out->lv[1][s] > 1u) out->lv[1][s] = 1;               /* the snare as a ghost: the break carries it */
        }
}
static uint32_t pz_scene_now(void) { return pz.autom ? PZ_ARR[pz.sect].scene : pz.scene; }
static void pz_rebuild(void)                                     /* the base or the scene changed: the bar to play */
{
    pz_scene_of(&pz_play, pz_scene_now());
    pz.qnext = 0;
    pz_dirty();
}
static void pz_undo_take(void) { pz_undo = pz_base; pz.has_undo = 1; }

/* ------------------------------------------------------------------ the bar into Felucca's steps --- */
static int pz_cond_ok(uint32_t cond, uint32_t bar, uint32_t fill)
{
    switch (cond) {
    case 1: return fill;                      /* FILL */
    case 2: return !fill;                     /* NOT FILL */
    case 3: return (bar & 1u) == 0u;          /* 1:2 */
    case 4: return (bar & 1u) == 1u;          /* 2:2 */
    case 5: return (bar & 3u) == 0u;          /* 1:4 */
    case 6: return (bar & 3u) == 3u;          /* 4:4 */
    case 7: return bar == 0u;                 /* FIRST */
    default: return 1;
    }
}
static const uint8_t PZ_CHANCE[4] = {100, 75, 50, 25};
static int pz_core(uint32_t l) { return l == 0u || l == 1u || l == 8u; }   /* never thinned: kick, snare, sub */
static int pz_rollable(uint32_t l) { return l == 1u || l == 2u || l == 3u || l == 9u || l == 11u || l >= 16u; }
/* one step of one bar for the four parts (the steps of trk[0..3]) */
static void pz_step(uint32_t s, uint32_t bar, const pz_ctx_t *c)
{
    const pz_pat_ram_t *p = c->p;
    step_t st[4];
    uint32_t l, k, hit[2] = {0, 0}, acc[2] = {0, 0}, loud[2] = {0, 0}, rat[2] = {0, 0}, ratl[2] = {0, 0}, nb[2] = {0, 0};
    const int32_t dens = clamp((int32_t)pz.dens + c->dens, 0, 100), rolls = clamp((int32_t)pz.rolls + c->rolls, 0, 100);
    const uint32_t fillstep = c->fill && s >= 12u;
    for (k = 0; k < 4u; k++) {
        memset(&st[k], 0, sizeof st[k]);
        st[k].time = ST_REST;
    }
    for (l = 0; l < 16u; l++) {
        uint32_t v = p->lv[l][s], x = p->xa[l][s], r = (x >> 2) & 3u, part = l >> 3, lane = l & 7u;
        if (fillstep && l == 1u) { static const uint8_t FV[4] = {1, 2, 2, 3}; v = FV[s - 12u]; r = (s == 15u) ? 3u : (pz_rand() & 1u); }
        if (fillstep && l == 5u && (s == 13u || s == 15u)) v = s == 15u ? 3u : 2u;
        if (fillstep && l == 7u && s == 15u) v = 0;
        if (c->build && l == 1u && (c->build >= 3u || !(s & 1u))) {   /* BUILD: the snare roll grows bar by bar */
            v = v > (c->build >= 3u ? 2u : 1u) ? v : (c->build >= 3u ? 2u : 1u);
            if (c->build >= 4u && s >= 8u) r = s >= 12u ? 3u : 1u;
        }
        if (!v) {
            /* DENSITY above 50: ghost hats and ghost snares on the free 16ths */
            if (dens > 50 && ((l == 3u && (s & 1u)) || (l == 9u && (s & 3u) == 3u)) && pz_pct((uint32_t)(dens - 50) * (l == 3u ? 70u : 40u) / 50u))
                v = 1;
            else
                continue;
        } else {
            if (!pz_cond_ok((x >> 4) & 7u, bar, c->fill)) continue;
            if (!pz_pct(PZ_CHANCE[x & 3u])) continue;
            if (dens < 50 && !pz_core(l) && pz_pct((uint32_t)(50 - dens) * (v == 1u || l >= 8u ? 2u : 1u))) continue;
        }
        if (!r && rolls && pz_rollable(l) && pz_pct((uint32_t)rolls / 4u)) r = 1u + pz_rand() % 3u;
        hit[part] |= 1u << lane;
        if (v == 3u) acc[part] |= 1u << lane;
        if (v >= 2u) loud[part] = 1;
        nb[part]++;
        if (r && r >= rat[part]) { rat[part] = r; ratl[part] = lane; }
    }
    /* a ratchet is a part's whole step: a rolled hit that shares its step moves to the other kit's same lane, or rolls alone */
    for (k = 0; k < 2u; k++) {
        if (rat[k] && nb[k] > 1u) {
            const uint32_t o = k ^ 1u, b = 1u << ratl[k];
            if (!hit[o] && ratl[k] != 0u) {
                hit[k] &= ~b; hit[o] |= b; acc[o] |= acc[k] & b; acc[k] &= ~b; loud[o] = 1; rat[o] = rat[k]; rat[k] = 0;
            } else if (ratl[k] == 0u) rat[k] = 0;   /* (never a rolled kick under other hits) */
        }
    }
    for (k = 0; k < 2u; k++)
        if (hit[k]) {
            st[k].time = ST_NOTE;
            st[k].hit = (uint8_t)hit[k];
            st[k].acc = (uint8_t)acc[k];
            st[k].vel = (uint8_t)(loud[k] ? 100u : 52u);
            step_set_ratchet(&st[k], rat[k] + 1u);
        }
    for (k = 0; k < 2u; k++) {               /* the breaks */
        uint32_t b = p->bk[k][s], x = p->xa[16u + k][s], r = (b >> 4) & 3u, sl = b & 15u;
        if (fillstep && k == 0u && (b & 0x80u)) { sl = pz_rand() & 15u; r = pz_rand() % 4u; }
        if (!(b & 0x80u)) continue;
        if (!pz_cond_ok((x >> 4) & 7u, bar, c->fill) || !pz_pct(PZ_CHANCE[x & 3u])) continue;
        if (dens < 30 && (s & 3u) && pz_pct((uint32_t)(30 - dens) * 3u)) continue;
        if (pz.chaos && pz_pct((uint32_t)pz.chaos / 2u)) sl = pz_rand() & 15u;
        if (!r && rolls && pz_pct((uint32_t)rolls / 5u)) r = 1u + pz_rand() % 3u;
        st[2u + k].time = ST_NOTE;
        st[2u + k].n = 1;
        st[2u + k].note[0] = (uint8_t)(SLC_BASE + sl);
        st[2u + k].vel = (uint8_t)((b & 0x40u) ? 127u : 100u);
        step_set_ratchet(&st[2u + k], r + 1u);
    }
    /* CHAOS also nudges KIT A's accents */
    if (pz.chaos && st[0].time == ST_NOTE && pz_pct((uint32_t)pz.chaos / 3u)) st[0].acc ^= (uint8_t)(st[0].hit & ~1u & (1u << (pz_rand() & 7u)));
    for (k = 0; k < 4u; k++) {
        fm1_irq_off();
        trk[k].step[s] = st[k];
        fm1_irq_on();
    }
}
/* the context of a bar: its pattern (pz_next once the next bar's scene is set), fill (AUTO: the last bar of a section of 8),
 * BUILD, the scene's density / rolls */
static void pz_ctx(pz_ctx_t *c, uint32_t next)
{
    uint32_t scene = pz_scene_now(), sect = pz.sect, sb = pz.sect_bar;
    if (next && pz.autom) {
        if (++sb >= PZ_ARR[sect].bars) { sb = 0; sect = sect + 1u >= PZ_NARR ? 1u : sect + 1u; }
        scene = PZ_ARR[sect].scene;
    } else if (next && pz.qscene != 0xFFu)
        scene = pz.qscene;
    c->p = next && pz.qnext ? &pz_next : &pz_play;
    c->fill = (uint8_t)(((pz.latched | pz.held_tr) >> TR_FILL & 1u) ||
                        (pz.autom && PZ_ARR[sect].bars >= 8u && sb + 1u == PZ_ARR[sect].bars));
    c->build = (uint8_t)(pz.autom && sect == PZ_ARR_BUILD ? sb + 1u : 0u);
    c->dens = (int8_t)(scene == 3u ? 25 : scene == 2u ? -10 : 0);
    c->rolls = (int8_t)(scene == 3u ? 20 : 0);
    if (c->build) { c->dens = (int8_t)(c->dens + (int8_t)(sb * 10u)); c->rolls = (int8_t)(sb * 15u); }
}
/* every frame: each step slot holds the bar it will play next (this bar after the playhead, the next one up to it); a slot
 * written for another bar or before the last change is written again (never the step playing) */
static void pz_render(void)
{
    const int playing = song.playing != 0u;
    const int32_t cur = playing ? (int32_t)(trk[0].seq_idx % 16u) : -1;
    pz_ctx_t now, nxt;
    uint32_t s;
    if (playing && pz.last_idx >= 0 && cur < pz.last_idx) {      /* the bar turned */
        pz.bar++;
        if (pz.autom && ++pz.sect_bar >= PZ_ARR[pz.sect].bars) {
            pz.sect_bar = 0;
            pz.sect = pz.sect + 1u >= PZ_NARR ? 1u : pz.sect + 1u;
        }
        int changed = 0;
        if (pz.qscene != 0xFFu && !pz.autom) { pz.scene = pz.qscene; pz.qscene = 0xFFu; changed = 1; }
        if (pz.qnext) { pz_play = pz_next; pz.qnext = 0; }
        else if (changed || pz.autom) pz_scene_of(&pz_play, pz_scene_now());
        pz_dirty();
        pz.sig = ~0u;
    }
    if (!playing && pz.last_idx >= 0) { pz.bar = 0; pz.sect = 0; pz.sect_bar = 0; pz_dirty(); }
    pz.last_idx = cur;
    /* the next bar's scene (AUTO, or one asked for with ARP): its pattern ready before the playhead reaches its slots */
    if (playing && !pz.qnext) {
        uint32_t ns = pz.autom ? (pz.sect_bar + 1u >= PZ_ARR[pz.sect].bars ? PZ_ARR[pz.sect + 1u >= PZ_NARR ? 1u : pz.sect + 1u].scene : PZ_ARR[pz.sect].scene)
                               : (pz.qscene != 0xFFu ? pz.qscene : pz.scene);
        if (ns != pz_scene_now()) { pz_scene_of(&pz_next, ns); pz.qnext = 1; pz_dirty(); }
    }
    pz_ctx(&now, 0);
    pz_ctx(&nxt, 1);
    for (s = 0; s < 16u; s++) {
        const uint32_t want = (playing && (int32_t)s <= cur) ? pz.bar + 1u : pz.bar;
        if ((int32_t)s == cur || (pz.slot_bar[s] == (uint8_t)want && pz.slot_ep[s] == (uint8_t)pz.epoch))
            continue;
        pz_step(s, want, want == pz.bar ? &now : &nxt);
        pz.slot_bar[s] = (uint8_t)want;
        pz.slot_ep[s] = (uint8_t)pz.epoch;
    }
}

/* ------------------------------------------------------------------ the sounds --- */
static const uint8_t *pz_sty_kit(void) { return PZ_STY_KIT[pz.sty % PZ_NSTY]; }
static uint32_t pz_brk_a(void) { return pz.kit ? PZ_KITS[pz.kit].ba : pz_sty_kit()[7]; }
static uint32_t pz_brk_b(void) { return pz.kit ? PZ_KITS[pz.kit].bb : pz_sty_kit()[8]; }
static uint32_t pz_src_idx(int32_t src)                         /* SLICE's SRC -> PZ_BRK_* */
{
    uint32_t i;
    for (i = 0; i < PZ_NBRK; i++) if (PZ_BRK_SRC[i] == (uint32_t)src) return i;
    return 0;
}
static int pz_brk_ok(uint32_t i) { return i < PZ_NBUILTIN || slc_get(PZ_BRK_SRC[i % PZ_NBRK]) != 0; }   /* a USR slot: if it holds one */
/* the semitones that bring a break's own tempo to the song's (12 log2 ratio, rounded), with the PITCH knob (64 = AUTO) */
static int32_t pz_auto_pitch(uint32_t brk)
{
    static const uint16_t R[25] = {1000, 1059, 1122, 1189, 1260, 1335, 1414, 1498, 1587, 1682, 1782, 1888, 2000,
                                   2119, 2245, 2378, 2520, 2670, 2828, 2997, 3175, 3364, 3564, 3776, 4000};
    uint32_t r, k;
    int32_t sgn = 1, st = 0;
    if (!PZ_BRK_BPM[brk % PZ_NBRK]) return clamp((int32_t)pz.pitch - 64, -24, 24);
    r = (uint32_t)song.g[G_BPM] * 1000u / PZ_BRK_BPM[brk % PZ_NBRK];
    if (r < 1000u) { r = 1000000u / (r ? r : 1u); sgn = -1; }
    for (k = 0; k < 24u && r > (R[k] + R[k + 1u]) / 2u; k++)
        st = (int32_t)k + 1;
    return clamp(sgn * st + (int32_t)pz.pitch - 64, -24, 24);
}
static void pz_pump(track_t *t, uint32_t amt)                    /* Felucca's LFO (1/4 SAW, FREE, UNI) on AMP: the sidechain duck */
{
    t->p[P_LSYNC] = 5; t->p[P_LWAVE] = 2; t->p[P_LTRIG] = 1; t->p[P_LPOL] = 1; t->p[P_LD_AMP] = 0;
    t->p[P_M4SRC] = amt ? 1 : 0; t->p[P_M4DST] = 4;
    t->p[P_M4AMT] = (int16_t)clamp((int32_t)amt / 2, 0, 63);
}
static void pz_part_common(track_t *t)
{
    t->p[P_SLEN] = 16; t->p[P_SDIV] = 2; t->p[P_SSWING] = 0; t->p[P_QUANT] = 0; t->p[P_TRANS] = 0; t->p[P_ROOT] = 0;
    t->p[P_AMODE] = 0; t->p[P_MUTE] = 0; t->p[P_DIST] = 0; t->p[P_CHOR] = 0; t->p[P_SLCR] = 0;
}
static void pz_mix(void)                                         /* MIX: levels, SPACE, PUMP; the breaks' pitch */
{
    const int32_t sp = pz.space;
    trk[0].p[P_LEVEL] = (int16_t)pz.drums;
    trk[1].p[P_LEVEL] = (int16_t)(pz.drums * 7 / 8);
    trk[2].p[P_LEVEL] = (int16_t)pz.breaks;
    trk[3].p[P_LEVEL] = (int16_t)(pz.breaks * 3 / 4);
    trk[0].p[P_REV] = (int16_t)(sp * 2 / 5); trk[0].p[P_DLY] = 0;
    trk[1].p[P_REV] = (int16_t)(sp / 2); trk[1].p[P_DLY] = (int16_t)(sp / 3);
    trk[2].p[P_REV] = (int16_t)(sp * 3 / 5); trk[2].p[P_DLY] = (int16_t)(sp / 5);
    trk[3].p[P_REV] = (int16_t)(sp * 3 / 5); trk[3].p[P_DLY] = (int16_t)(sp / 4);
    pz_pump(&trk[1], pz.pump); pz_pump(&trk[2], pz.pump * 3u / 4u); pz_pump(&trk[3], pz.pump);
    trk[2].p[P_E3] = (int16_t)pz_auto_pitch(pz.brk);
    trk[3].p[P_E3] = (int16_t)pz_auto_pitch(pz_src_idx(trk[3].p[P_E0]));
}
static void pz_keep(void);
static void pz_sounds(void)                                      /* the four parts' sounds from the kit and the style */
{
    const uint8_t *sk = pz_sty_kit();
    const pz_kit_t *K = &PZ_KITS[pz.kit % PZ_NKIT];
    const uint32_t ka = pz.kit ? K->ka : sk[0], kick = pz.kit ? K->kick : sk[1], kb = pz.kit ? K->kb : sk[2];
    uint32_t i;
    for (i = 0; i < NTRK; i++) load_begin(&trk[i], UNDO_SOUND);
    for (i = 0; i < 2u; i++) {
        track_t *t = &trk[i];
        if (t->eng_req != ENGI_DRUM) set_engine_of(t, ENGI_DRUM);
        apply_preset_to(t, 0);
        pz_part_common(t);
        t->p[P_SGATE] = 64;
        t->p[P_E0] = (int16_t)(i ? kb : ka);
        t->p[P_E5] = 100;
        t->p[P_E6] = (int16_t)(i ? 1u : kick);
        if (!i) {
            t->p[P_E1] = (int16_t)(pz.kit ? K->tune : sk[3]); t->p[P_E3] = (int16_t)(pz.kit ? K->dec : sk[4]);
            t->p[P_E4] = (int16_t)(pz.kit ? K->snap : sk[5]); t->p[P_E7] = (int16_t)(pz.kit ? K->drv : sk[6]);
        } else {
            t->p[P_E1] = 52; t->p[P_E3] = 82; t->p[P_E4] = 56; t->p[P_E7] = 6;   /* the layer: lower, longer (the sub) */
        }
        t->p[P_PAN] = 0;
    }
    pz.brk = (uint8_t)pz_brk_a();
    for (i = 2; i < 4u; i++) {
        track_t *t = &trk[i];
        if (t->eng_req != PZ_ENG_SLICE) set_engine_of(t, PZ_ENG_SLICE);
        apply_preset_to(t, 0);
        pz_part_common(t);
        t->p[P_SGATE] = 120;                                        /* GATE: each slice cut at the next step */
        t->p[P_E0] = PZ_BRK_SRC[(i == 2u ? pz.brk : pz_brk_b()) % PZ_NBRK];
        t->p[P_E1] = 2;                                             /* DIV 16 */
        t->p[P_E2] = 0;                                             /* START */
        t->p[P_E4] = 1;                                             /* MODE GATE */
        t->p[P_E5] = 0;                                             /* REV OFF */
        t->p[P_ATK] = 0; t->p[P_DEC] = 64; t->p[P_SUS] = 127; t->p[P_REL] = 8;
        t->p[P_PAN] = (int16_t)(i == 3u ? 18 : 0);
    }
    if (!pz.kit) { pz.pump = sk[9]; pz.space = sk[10]; }
    pz_mix();
    for (i = 0; i < NTRK; i++) load_end(&trk[i]);
    song.sel = 0;
    song.grid = 1;                                                  /* the black keys play KIT A's lanes (seq.c grid_key_note) */
    song.rec = 0;
    pz_keep();
    pz_dirty();
}
static void pz_breaks_src(void)                                  /* BREAK page K4: the break of BREAK A (B another one) */
{
    trk[2].p[P_E0] = PZ_BRK_SRC[pz.brk % PZ_NBRK];
    trk[3].p[P_E0] = PZ_BRK_SRC[(pz.brk % PZ_NBUILTIN + 1u + (pz.kit & 1u)) % PZ_NBUILTIN];
    pz_mix();
}

/* ------------------------------------------------------------------ what it remembers --- */
static void pz_keep(void)
{
    int16_t *k = &trk[0].p[PZ_KEEP];
    k[0] = PZ_MARK; k[1] = pz.entry; k[2] = pz.pat; k[3] = pz.kit; k[4] = pz.scene; k[5] = pz.dens; k[6] = pz.rolls;
    k[7] = pz.chaos; k[8] = pz.pitch; k[9] = pz.brk; k[10] = pz.space; k[11] = pz.pump; k[12] = (int16_t)(pz.mine | pz.autom << 1);
    k[13] = (int16_t)(pz.gen & 127u); k[14] = (int16_t)((pz.gen >> 7) & 127u); k[15] = (int16_t)(pz.mutes & 127u);
    k[16] = (int16_t)((pz.mutes >> 7) & 1u); k[17] = pz.drums; k[18] = pz.breaks; k[19] = (int16_t)(pz.midi_out & 1u);
    {   /* the tricks' motion: 16 steps x 11 bits in 7-bit values, KIT B's 20 and BREAK A's first 6; its mark after them */
        int16_t *m1 = &trk[1].p[PZ_KEEP], *m2 = &trk[2].p[PZ_KEEP];
        uint32_t bit = 0, i;
        for (i = 0; i < 26u; i++) {
            uint32_t v = 0, b;
            for (b = 0; b < 7u; b++, bit++)
                if (bit < 176u && ((pz.motion[bit / 11u] >> (bit % 11u)) & 1u)) v |= 1u << b;
            if (i < 20u) m1[i] = (int16_t)v; else m2[i - 20u] = (int16_t)v;
        }
        m2[6] = PZ_MARK;
    }
}
static void pz_motion_recover(void)
{
    const int16_t *m1 = &trk[1].p[PZ_KEEP], *m2 = &trk[2].p[PZ_KEEP];
    uint32_t bit = 0, i;
    memset(pz.motion, 0, sizeof pz.motion);
    if (m2[6] != PZ_MARK) return;
    for (i = 0; i < 26u; i++) {
        const uint32_t v = (uint32_t)(i < 20u ? m1[i] : m2[i - 20u]) & 127u;
        uint32_t b;
        for (b = 0; b < 7u; b++, bit++)
            if (bit < 176u && ((v >> b) & 1u)) pz.motion[bit / 11u] |= (uint16_t)(1u << (bit % 11u));
    }
}
static void pz_base_from_steps(void)                             /* MY PATTERN after a power-on: the bar as it was kept */
{
    uint32_t l, s;
    memset(&pz_base, 0, sizeof pz_base);
    for (s = 0; s < 16u; s++) {
        for (l = 0; l < 16u; l++) {
            const step_t *st = &trk[l >> 3].step[s];
            if (st->time == ST_NOTE && ((st->hit >> (l & 7u)) & 1u))
                pz_base.lv[l][s] = (uint8_t)(((st->acc >> (l & 7u)) & 1u) ? 3u : st->vel > 70u ? 2u : 1u);
        }
        for (l = 0; l < 2u; l++) {
            const step_t *st = &trk[2u + l].step[s];
            if (st->time == ST_NOTE && st->n)
                pz_base.bk[l][s] = (uint8_t)(0x80u | (st->vel >= 127u ? 0x40u : 0u) | ((uint32_t)(st->note[0] - SLC_BASE) & 15u));
        }
    }
}
static void pz_entry_load(uint32_t e);
static int pz_recover(void)
{
    const int16_t *k = &trk[0].p[PZ_KEEP];
    if (trk[0].eng_req != ENGI_DRUM || trk[1].eng_req != ENGI_DRUM || trk[2].eng_req != PZ_ENG_SLICE || trk[3].eng_req != PZ_ENG_SLICE || k[0] != PZ_MARK)
        return 0;
    pz.entry = (uint8_t)(k[1] % (int16_t)PZ_NENTRY);
    pz.sty = (uint8_t)(pz.entry < PZ_NSTY ? pz.entry : PZ_SCENE[pz.entry - PZ_NSTY][0]);
    pz.pat = (uint8_t)(k[2] % PZ_NPAT); pz.kit = (uint8_t)(k[3] % (int16_t)PZ_NKIT); pz.scene = (uint8_t)(k[4] & 3);
    pz.dens = (uint8_t)clamp(k[5], 0, 100); pz.rolls = (uint8_t)clamp(k[6], 0, 100); pz.chaos = (uint8_t)clamp(k[7], 0, 100);
    pz.pitch = (uint8_t)clamp(k[8], 52, 76); pz.brk = (uint8_t)(k[9] % (int16_t)PZ_NBRK); pz.space = (uint8_t)clamp(k[10], 0, 127);
    pz.pump = (uint8_t)clamp(k[11], 0, 127); pz.mine = (uint8_t)(k[12] & 1); pz.autom = (uint8_t)((k[12] >> 1) & 1);
    pz.gen = (uint16_t)((k[13] & 127) | (k[14] & 127) << 7); pz.mutes = (uint16_t)((k[15] & 127) | (k[16] & 1) << 7);
    pz.drums = (uint8_t)clamp(k[17], 0, 127); pz.breaks = (uint8_t)clamp(k[18], 0, 127); pz.midi_out = (uint8_t)(k[19] & 1);
    if (!pz_brk_ok(pz.brk)) pz.brk = 0;
    pz_motion_recover();
    pz.swing = (uint8_t)song.g[G_SWING];
    if (pz.mine) pz_base_from_steps();
    else {
        pz_load(pz.sty, pz.pat);
        if (pz.gen >= PZ_NPAT) pz_vary(&pz_base, pz.gen * 31u, 35u);
    }
    song.grid = 1; song.sel = 0; song.rec = 0;
    pz.qscene = 0xFFu;
    pz_rebuild();
    return 1;
}

/* ------------------------------------------------------------------ styles, scenes, patterns --- */
static void pz_pattern(uint32_t pat, int tempo)                  /* pattern pat of the style (GENERATE) */
{
    pz_undo_take();
    pz.pat = (uint8_t)(pat % PZ_NPAT);
    pz_load(pz.sty, pz.pat);
    if (pz.gen >= PZ_NPAT) pz_vary(&pz_base, pz.gen * 31u, 35u);
    if (tempo) song.g[G_BPM] = PZ_PAT_BPM[pz.sty][pz.pat];
    pz.mine = 0;
    pz_rebuild();
    pz_mix();
    pz_keep();
}
static void pz_entry_load(uint32_t e)                            /* PRESETS: a style (its first pattern), or a scene */
{
    e %= PZ_NENTRY;
    memset(pz.motion, 0, sizeof pz.motion);
    pz.entry = (uint8_t)e;
    pz.gen = 0;
    pz.dens = 50; pz.rolls = 0; pz.chaos = 0;
    if (e < PZ_NSTY) { pz.sty = (uint8_t)e; pz.pat = 0; }
    else {
        const uint8_t *sc = PZ_SCENE[e - PZ_NSTY];
        pz.sty = sc[0]; pz.pat = sc[1]; pz.gen = sc[1];
        pz.dens = (uint8_t)(30u + sc[2] / 2u);
        pz.rolls = (uint8_t)(sc[2] > 70u ? (sc[2] - 70u) : 0u);
    }
    pz.swing = PZ_STY_SWING[pz.sty];
    song.g[G_SWING] = pz.swing;
    pz.scene = 0; pz.qscene = 0xFFu;
    pz_sounds();
    pz_pattern(pz.pat, 1);
}
static void pz_scene_go(uint32_t s)                              /* ARP: the next scene, on the bar (at once while stopped) */
{
    s &= 3u;
    if (!song.playing) { pz.scene = (uint8_t)s; pz.qscene = 0xFFu; pz_rebuild(); }
    else { pz.qscene = (uint8_t)s; pz.qnext = 0; pz_dirty(); }
    pz_keep();
}

/* ------------------------------------------------------------------ the hooks Felucca's pages call (none shown) --- */
static int an_page(uint32_t g) { return g >= GR_AN_ALIGN && g <= GR_AN_VISION; }
static void an_knob(uint32_t g, uint32_t slot, int32_t steps) { (void)g; (void)slot; (void)steps; }
static void an_oct(void) {}
static const char *an_act_name(void) { return ""; }
static void an_graph(uint32_t g) { (void)g; }
static void an_columns(uint32_t g) { uint32_t c; (void)g; for (c = 0; c < 4u; c++) draw_column(c, "-", "", "", VAL(c), -1, ICON_AUTO); }
static uint32_t an_sig(void) { return 0; }
static void an_home_vision(void) {}

/* ------------------------------------------------------------------ the tricks and mutes --- */
static const uint8_t PZ_TRICK_PF[PZ_NTRICK] = {PF_R8, PF_R16, PF_R32, PF_REV, PF_TAPE, PF_LPF, PF_ETHR, PF_N, PF_N, PF_FLG, PF_N};
static void pz_apply_live(void)                                  /* every frame: the effects, CRUSH, the mutes, FILL */
{
    const uint32_t on = pz.latched | pz.held_tr | (song.playing ? pz.motion[trk[0].seq_idx % 16u] : 0u);
    uint32_t fx = 0, t, m = pz.mutes, dm0 = 0, dm1 = 0;
    for (t = 0; t < PZ_NTRICK; t++)
        if ((on >> t) & 1u && PZ_TRICK_PF[t] < PF_N) fx |= PF_BIT(PZ_TRICK_PF[t]);
    if (pz.autom && pz.sect == PZ_ARR_BUILD && pz.sect_bar + 1u >= PZ_ARR[pz.sect].bars && song.playing) fx |= PF_BIT(PF_HPF);   /* BUILD: the riser */
    if ((on >> TR_DROP) & 1u) m |= 1u | 1u << 6 | 1u << 7;      /* DROP: kicks and breaks out while it is held */
    if (m & 1u) { dm0 |= 1u << 0; dm1 |= 1u << 0; }              /* KICK: A's kick, B's sub */
    if (m & 2u) { dm0 |= 1u << 1; dm1 |= 1u << 1; }              /* SNARE */
    if (m & 4u) { dm0 |= 1u << 2; dm1 |= 1u << 2; }              /* CLAP */
    if (m & 8u) { dm0 |= 3u << 3; dm1 |= 3u << 3; }              /* HATS */
    if (m & 16u) { dm0 |= 7u << 5; dm1 |= 7u << 5; }             /* PERC */
    drum_mute[0] = (uint8_t)dm0;
    drum_mute[1] = (uint8_t)dm1;
    if (m & 32u) fx |= PF_BIT(PF_M1 + 1u);                        /* LAYER, BREAK A, BREAK B: the parts (ramped) */
    if (m & 64u) fx |= PF_BIT(PF_M1 + 2u);
    if (m & 128u) fx |= PF_BIT(PF_M1 + 3u);
    an_live_fx = fx;
    seq_midi_out = pz.midi_out;
    perf_k[1] = (int8_t)((on >> TR_CRUSH) & 1u ? 72 : 0);
    seq_fill = (uint8_t)((on >> TR_FILL) & 1u);
}
static void pz_trick_down(uint32_t t)
{
    pz.tr_ms[t] = fm1_ms | 1u;
    pz.held_tr |= (uint16_t)(1u << t);
    if ((pz.latched >> t) & 1u) pz.latched &= (uint16_t)~(1u << t), pz.tr_ms[t] = 0;   /* a tap on a latched one: off */
    if (t == TR_FILL) pz_dirty();
    pz_hot(40u + t);
}
static void pz_trick_up(uint32_t t)
{
    if (!((pz.held_tr >> t) & 1u)) return;
    pz.held_tr &= (uint16_t)~(1u << t);
    if (pz.tr_ms[t] && fm1_ms - (pz.tr_ms[t] & ~1u) < 260u) pz.latched |= (uint16_t)(1u << t);   /* a tap latches */
    if (t == TR_FILL) pz_dirty();
    pz.sig = ~0u;
}

/* ------------------------------------------------------------------ the keys and the buttons --- */
/* key k (0 = F3 .. 26 = G5): black place 0..7 a pad, white place 0..7 a mute, white 8..15 and black 8..10 the tricks */
static void pz_key(uint32_t k, int down)
{
    const uint32_t place = key_place(k), black = (uint32_t)key_black(k);
    if (black && place < 8u) {                                   /* a pad: Felucca plays it; REC writes it into the pattern */
        if (!down) return;
        pz.flash[place] = 6;
        if (pz.rec && song.playing) {
            const track_t *t = &trk[0];
            const uint32_t stepq8 = (uint32_t)(44100u * 60u / 4u / (uint32_t)(song.g[G_BPM] > 0 ? song.g[G_BPM] : 120)) << 8;
            uint32_t s = t->seq_idx % 16u;
            if (t->seq_pos > stepq8 / 2u) s = (s + 1u) & 15u;          /* the nearest 16th */
            if (pz.rec == 1u) { pz_undo_take(); pz.rec = 2; }
            pz_base.lv[place][s] = (uint8_t)(pz_base.lv[place][s] >= 2u ? 3u : 2u);
            pz_base.xa[place][s] = 0;
            pz_play.lv[place][s] = pz_base.lv[place][s];
            if (pz.qnext) pz_next.lv[place][s] = pz_base.lv[place][s];
            /* (the slots already written keep it out of this pass: the key sounded it; it plays from the next bar) */
            pz.mine = 1;
            pz_keep();
            pz.sig = ~0u;
        }
        return;
    }
    if (!black && place < 8u) {                                  /* a mute (a tap toggles) */
        if (!down) return;
        pz.mutes ^= (uint16_t)(1u << place);
        pz_keep();
        pz_hot(30u + place);
        return;
    }
    {
        const uint32_t t = !black ? place - 8u : place - 8u + 8u;   /* white 8..15: tricks 0..7; black 8..10: 8..10 */
        if (t >= PZ_NTRICK) return;
        if (down) pz_trick_down(t); else pz_trick_up(t);
    }
}
static void pz_tap(void)                                         /* FX: TAP TEMPO (the last taps, 0.25 .. 1.5 s apart) */
{
    const uint32_t now = fm1_ms;
    uint32_t i, n = 0, sum = 0;
    if (pz.ntap && now - pz.tap_ms[(pz.ntap - 1u) & 3u] > 1500u) pz.ntap = 0;
    pz.tap_ms[pz.ntap & 3u] = now;
    pz.ntap++;
    for (i = 1; i < pz.ntap && i < 4u; i++) {
        const uint32_t d = pz.tap_ms[(pz.ntap - i) & 3u] - pz.tap_ms[(pz.ntap - i - 1u) & 3u];
        if (d >= 250u && d <= 1500u) { sum += d; n++; }
    }
    if (n) { song.g[G_BPM] = (int16_t)clamp((int32_t)(60000u * n / sum), 40, 240); pz_mix(); }
    pz_hot(12);
}
static void pz_knob(uint32_t k, int32_t s)                       /* K1..K4 on the page */
{
    track_t *A = &trk[0];
    switch (pz.page * 4u + k) {
    case 0: pz.swing = (uint8_t)clamp((int32_t)pz.swing + s, 0, 100); song.g[G_SWING] = pz.swing; break;
    case 1: pz.dens = (uint8_t)clamp((int32_t)pz.dens + s * 2, 0, 100); pz_dirty(); break;
    case 2: pz.rolls = (uint8_t)clamp((int32_t)pz.rolls + s * 2, 0, 100); pz_dirty(); break;
    case 3: pz.chaos = (uint8_t)clamp((int32_t)pz.chaos + s * 2, 0, 100); pz_dirty(); break;
    case 4: A->p[P_E1] = (int16_t)clamp(A->p[P_E1] + s * 2, 0, 127); break;
    case 5: A->p[P_E3] = (int16_t)clamp(A->p[P_E3] + s * 2, 0, 127); break;
    case 6: A->p[P_E4] = (int16_t)clamp(A->p[P_E4] + s * 2, 0, 127); break;
    case 7: A->p[P_E7] = (int16_t)clamp(A->p[P_E7] + s * 2, 0, 127); break;
    case 8: pz.pitch = (uint8_t)clamp((int32_t)pz.pitch + s, 52, 76); pz_mix(); break;
    case 9: trk[2].p[P_E6] = trk[3].p[P_E6] = (int16_t)clamp(trk[2].p[P_E6] + s * 2, 8, 127); break;
    case 10: trk[2].p[P_E7] = trk[3].p[P_E7] = (int16_t)clamp(trk[2].p[P_E7] + s * 2, 8, 127); break;
    case 11: {                                                    /* the next break that is there */
        uint32_t i;
        for (i = 0; i < PZ_NBRK; i++) {
            pz.brk = (uint8_t)((pz.brk + (s > 0 ? 1u : PZ_NBRK - 1u)) % PZ_NBRK);
            if (pz_brk_ok(pz.brk)) break;
        }
        pz_breaks_src();
        break;
    }
    case 12: pz.drums = (uint8_t)clamp((int32_t)pz.drums + s * 2, 0, 127); pz_mix(); break;
    case 13: pz.breaks = (uint8_t)clamp((int32_t)pz.breaks + s * 2, 0, 127); pz_mix(); break;
    case 14: pz.space = (uint8_t)clamp((int32_t)pz.space + s * 2, 0, 127); pz_mix(); break;
    default: pz.pump = (uint8_t)clamp((int32_t)pz.pump + s * 2, 0, 127); pz_mix(); break;
    }
    pz_keep();
    pz_hot(100u + k + pz.page * 4u);
}
/* MEMORY (hold SAVE): Felucca's four project slots A..D keep the whole of PULSAR (the parts' sounds, the pattern, the
 * knobs, the tricks' motion: pz_keep); saved and loaded while stopped (a flash write stalls the audio) */
static void pz_slot_name(char *b, uint32_t n)
{
    char t[16];
    uint32_t i;
    str_cpy(t, pz.entry < PZ_NSTY ? PZ_STY_NAME[pz.sty] : PZ_SCENE_NAME[pz.entry - PZ_NSTY], 9);
    for (i = 0; t[i]; i++) if (t[i] == ' ') { t[i] = 0; break; }
    str_cpy(b, t, n);
    if (str_len(b) + 3u < n) { str_cpy(b + str_len(b), " ", 2); fmt_int(b + str_len(b), pz.pat + 1u); }
}
static void pz_mem_save(void)
{
    char nm[16];
    if (song.playing) { pz_hot(52); return; }
    pz_keep();
    pz_slot_name(nm, sizeof nm);
    if (!project_save_as(pz.slot & 3u, nm)) pz_hot(50); else pz_hot(52);
}
static void pz_mem_load(void)
{
    if (song.playing) { pz_hot(55); return; }
    if (!project_used(pz.slot & 3u)) { pz_hot(53); return; }
    project_load(pz.slot & 3u);
    if (!pz_recover()) { pz_hot(53); return; }
    pz.mem = 0;
    pz_hot(51);
}
static const uint8_t PZ_CLOCKS = 3u;
static void pz_setup_knob(uint32_t k, int32_t s)                 /* HOME 3: SETUP (CLOCK, MIDI OUT, MIDI IN) */
{
    if (k == 0u) song.g[G_CLOCK] = (int16_t)((song.g[G_CLOCK] + (s > 0 ? 1 : PZ_CLOCKS - 1)) % PZ_CLOCKS);
    else if (k == 1u) pz.midi_out ^= 1u;
    else if (k == 2u) song.g[G_MIDI] = (int16_t)(song.g[G_MIDI] ? 0 : 1);
    pz_keep();
    settings_later();
    pz.sig = ~0u;
}
static void pz_long_press(uint32_t which, int is_long)           /* SAVE (0) and REC (1): a tap or a hold */
{
    if (which == 0u) {
        if (is_long) { pz.mem ^= 1u; pz.info = 0; }
        else if (pz.mem) pz.mem = 0;
        else {                                                    /* UNDO (again: REDO) */
            if (pz.has_undo) { pz_pat_ram_t t = pz_base; pz_base = pz_undo; pz_undo = t; pz.mine = 1; pz_rebuild(); pz_keep(); }
            pz_hot(18);
        }
    } else {
        if (is_long) { memset(pz.motion, 0, sizeof pz.motion); pz_keep(); pz_hot(54); }
        else { pz.rec = pz.rec ? 0u : 1u; pz_hot(17); }
    }
    pz.sig = ~0u;
}
static void pz_input(void)
{
    uint32_t pressed = fm1_input_edges(0), id, b, keys, ch, k;
    int32_t s;
    midi_take();
    midi_pc_poll();
    fm6_poll();
    settings_later_poll();
    if (!pz.booted) return;
    if (pz.mem) {                                                  /* MEMORY: PRESETS or K1 the slot, OCT+ save, OCT- load */
        if ((s = panel_enc(EN_PRESET)) != 0 || (s = panel_enc(EN_K1)) != 0) { pz.slot = (uint8_t)((pz.slot + (s > 0 ? 1u : 3u)) & 3u); pz.sig = ~0u; }
    } else if ((s = panel_enc(EN_PRESET)) != 0) {                 /* STYLE / SCENE */
        pz_entry_load((pz.entry + (s > 0 ? 1u : PZ_NENTRY - 1u)) % PZ_NENTRY);
        pz_hot(10);
    }
    if ((s = panel_enc(EN_ALGO)) != 0) {                          /* KIT */
        pz.kit = (uint8_t)((pz.kit + (s > 0 ? 1u : PZ_NKIT - 1u)) % PZ_NKIT);
        pz_sounds();
        pz_hot(11);
    }
    if ((s = panel_enc(EN_SELECT)) != 0) {                        /* TEMPO */
        song.g[G_BPM] = (int16_t)clamp(song.g[G_BPM] + s, 40, 240);
        pz_mix();
        pz_hot(12);
    }
    for (k = 0; k < 4u; k++)
        if ((s = panel_enc(EN_K1 + k)) != 0) {
            if (pz.info == 3u) pz_setup_knob(k, s);
            else if (!pz.mem) pz_knob(k, s);
        }
    keys = fm1_in.notes | fm1_input_note_edges();
    ch = keys ^ pz.keys;
    for (k = 0; k < 27u && ch; k++)
        if ((ch >> k) & 1u) pz_key(k, (int)((keys >> k) & 1u));
    if ((keys & ~fm1_in.notes) != 0u)                             /* tapped and let go between two frames */
        for (k = 0; k < 27u; k++)
            if (((keys & ~fm1_in.notes) >> k) & 1u) pz_key(k, 0);
    pz.keys = fm1_in.notes;
    for (id = 0; id < 14u; id++) {
        if (!((pressed >> id) & 1u))
            continue;
        b = panel_btn_of(id);
        switch (b) {
        case B_PLAY: transport_req = song.playing || chain_busy() || seq_counting() ? 2u : 1u; break;
        case B_OCTUP:                                             /* GENERATE (MEMORY: save) */
            if (pz.mem) { pz_mem_save(); break; }
            pz.gen++;
            pz_pattern(pz.gen % PZ_NPAT, pz.gen < PZ_NPAT);
            pz_hot(13); break;
        case B_OCTDN:                                             /* VARY (MEMORY: load) */
            if (pz.mem) { pz_mem_load(); break; }
            pz_undo_take();
            pz_vary(&pz_base, fm1_ms ^ pz_rand(), 45u);
            pz.mine = 1; pz_rebuild(); pz_keep(); pz_hot(14); break;
        case B_ARP: pz.autom = 0; pz_scene_go((pz.qscene != 0xFFu ? pz.qscene : pz.scene) + 1u); pz_hot(15); break;
        case B_SEQ:
            pz.autom ^= 1u; pz.sect = 0; pz.sect_bar = 0; pz.qscene = 0xFFu; pz_rebuild(); pz_keep(); pz_hot(16); break;
        case B_SCL: pz.page = PZ_GROOVE; pz_hot(20); break;
        case B_ENV: pz.page = PZ_KITP; pz_hot(20); break;
        case B_LFO: pz.page = PZ_BREAKP; pz_hot(20); break;
        case B_GLO: pz.page = PZ_MIX; pz_hot(20); break;
        case B_REC: pz.lp_pend |= 2u; pz.lp_ms[1] = fm1_ms | 1u; break;   /* a tap: REC; held: the motion cleared */
        case B_FX: pz_tap(); break;
        case B_SAVE: pz.lp_pend |= 1u; pz.lp_ms[0] = fm1_ms | 1u; break;  /* a tap: UNDO; held: MEMORY */
        case B_EDIT:
            lang_es ^= 1u;
            ui_idle = (uint8_t)(lang_es ? ui_idle | 0x80u : ui_idle & 0x7Fu);
            settings_later();
            break;
        case B_HOME: pz.mem = 0; pz.info = (uint8_t)((pz.info + 1u) % 4u); break;   /* the controls, the keys, SETUP */
        default: break;
        }
        pz.sig = ~0u;
    }
    for (k = 0; k < 2u; k++)                                       /* SAVE and REC: tap or hold (0.65 s) */
        if ((pz.lp_pend >> k) & 1u) {
            const uint32_t held = (fm1_in.buttons >> panel.btn[k ? B_REC : B_SAVE]) & 1u;
            if (held && fm1_ms - (pz.lp_ms[k] & ~1u) >= 650u) { pz.lp_pend &= (uint8_t)~(1u << k); pz_long_press(k, 1); }
            else if (!held) { pz.lp_pend &= (uint8_t)~(1u << k); pz_long_press(k, 0); }
        }
}

/* ------------------------------------------------------------------ the main loop --- */
static void pz_poll(void)
{
    lang_es = (uint8_t)(ui_idle >> 7);
    if (!pz.booted) {
        pz.booted = 1;
        pz.rnd ^= fm1_ms * 2654435761u;
        pz.last_idx = -1;
        pz.qscene = 0xFFu;
        pz.dens = 50; pz.pitch = 64; pz.drums = 104; pz.breaks = 92;
        if (!pz_recover()) { pz.kit = 0; pz.drums = 104; pz.breaks = 92; pz_entry_load(0); }
    }
    pz_render();
    if (pz.rec && song.playing) {                                  /* REC: the tricks played go into the motion */
        const uint32_t cur = trk[0].seq_idx % 16u, on = (pz.latched | pz.held_tr) & 0x7FFu;
        if (on & ~pz.motion[cur]) { pz.motion[cur] |= (uint16_t)on; pz_keep(); if (pz.rec == 1u) pz.rec = 2; pz.sig = ~0u; }
    }
    pz_apply_live();
    {   /* the flashes: KIT A's lanes as they play */
        static int32_t seen = -1;
        const int32_t cur = song.playing ? (int32_t)(trk[0].seq_idx % 16u) : -1;
        uint32_t i;
        if (cur != seen) {
            seen = cur;
            if (cur >= 0) {
                const step_t *st = &trk[0].step[cur];
                for (i = 0; i < 8u; i++) if (st->time == ST_NOTE && ((st->hit >> i) & 1u)) pz.flash[i] = 5;
                if (trk[2].step[cur].time == ST_NOTE) pz.flash[8] = 5;
            }
            for (i = 0; i < 16u; i++) if (pz.flash[i]) pz.flash[i]--;
        }
    }
}

/* ------------------------------------------------------------------ the screen --- */
#define PZ_INK RGB(10, 11, 16)
#define PZ_CARBON RGB(24, 26, 34)
#define PZ_LINE RGB(48, 51, 62)
#define PZ_COPY RGB(236, 240, 245)
#define PZ_MUTED RGB(140, 146, 160)
#define PZ_RED RGB(255, 64, 72)
#define PZ_BLUE RGB(120, 190, 255)
static uint16_t pz_col(void) { return PZ_STY_COLOR[pz.sty % PZ_NSTY]; }
#define PZ_GX 45                                              /* the grid's first column (the row names before it) */
static const char *const PZ_ROW[11] = {"KICK", "SNR", "CLAP", "HAT", "OPEN", "TOM", "RIM", "BELL", "LAYR", "BRK A", "BRK B"};
static uint32_t pz_row_muted(uint32_t r)
{
    static const uint8_t G[11] = {0, 1, 2, 3, 3, 4, 4, 4, 5, 6, 7};
    return (pz.mutes >> G[r]) & 1u;
}
static void pz_entry_name(char *b, uint32_t n)
{
    if (pz.entry < PZ_NSTY) str_cpy(b, PZ_STY_NAME[pz.sty], n);
    else str_cpy(b, PZ_SCENE_NAME[pz.entry - PZ_NSTY], n);
}
static void pz_pat_name(char *b, uint32_t n)
{
    if (pz.mine) { str_cpy(b, "MY PATTERN", n); return; }
    str_cpy(b, PZ_PAT_NAME[pz.sty][pz.pat], n);
    if (pz.sty < PZ_NCLASSIC && str_len(b) + 10u < n) { str_cpy(b + str_len(b), "  ", 3); str_cpy(b + str_len(b), PZ_LEVEL_NAME[PZ_PAT_LEVEL[pz.sty][pz.pat] % 3u], 8); }
    if (pz.gen >= PZ_NPAT && str_len(b) + 6u < n) { str_cpy(b + str_len(b), " +MUT ", 7); fmt_int(b + str_len(b), pz.gen / PZ_NPAT); }
}
/* the grid: 11 rows (KIT A's lanes, the layer, the breaks) x 16 steps of the bar playing (the pattern, not one roll of it) */
static void pz_grid(int32_t cur)
{
    const pz_pat_ram_t *p = &pz_play;
    const uint16_t col = pz_col();
    uint32_t r, s;
    cv_begin(240, 116, PZ_INK);
    for (s = 0; s < 16u; s += 4u) cv_rect(PZ_GX + (int32_t)s * 12, 1, 47, 2, (int32_t)s / 4 == cur / 4 && cur >= 0 ? col : PZ_LINE);
    for (s = 0; s < 16u; s++) if (pz.motion[s]) cv_rect(PZ_GX + (int32_t)s * 12 + 3, 0, 5, 4, PZ_COPY);   /* the recorded tricks */
    for (r = 0; r < 11u; r++) {
        const int32_t y = 5 + (int32_t)r * 10;
        const uint32_t muted = pz_row_muted(r);
        const uint16_t lc = muted ? PZ_RED : r < 8u && pz.flash[r] ? col : r == 9u && pz.flash[8] ? col : PZ_MUTED;
        cv_text_on(2, y - 2, &AF_S, PZ_ROW[r], lc, PZ_INK);
        for (s = 0; s < 16u; s++) {
            const int32_t x = PZ_GX + (int32_t)s * 12;
            uint32_t v = 0, x8 = 0, sl = 0, isb = r >= 9u;
            uint16_t c;
            if (r < 8u) { v = p->lv[r][s]; x8 = p->xa[r][s]; }
            else if (r == 8u) { uint32_t l; for (l = 8; l < 16u; l++) { if (p->lv[l][s] > v) v = p->lv[l][s]; x8 |= p->xa[l][s]; } }
            else { const uint32_t b = p->bk[r - 9u][s]; v = b & 0x80u ? (b & 0x40u ? 3u : 2u) : 0u; sl = b & 15u; x8 = p->xa[16u + r - 9u][s] | ((b >> 4) & 3u) << 2; }
            c = (int32_t)s == cur ? ux_mix(PZ_CARBON, col, 30) : (s & 4u) ? PZ_CARBON : RGB(32, 35, 45);
            cv_rect(x, y, 11, 9, c);
            if (!v) { if (muted) cv_rect(x, y + 4, 11, 1, PZ_RED); continue; }
            c = muted ? PZ_LINE : v == 3u ? col : v == 2u ? ux_mix(PZ_INK, col, 72) : ux_mix(PZ_INK, col, 38);
            if (isb) {                                     /* a slice: its number as the height */
                const int32_t h = 2 + (int32_t)sl * 7 / 15;
                cv_rect(x + 1, y + 9 - h, 9, h, c);
            } else if (x8 & 3u) {                          /* a chance: hollow */
                cv_frame(x + 1, y + 1, 9, 7, c);
            } else
                cv_rect(x + 1, y + 1, 9, 7, c);
            if ((x8 >> 2) & 3u) { uint32_t q; for (q = 0; q <= ((x8 >> 2) & 3u); q++) cv_rect(x + 1 + (int32_t)q * 3, y + 7, 2, 2, PZ_COPY); }
            if (((x8 >> 4) & 7u) == 1u) cv_rect(x + 4, y - 1, 3, 2, PZ_BLUE);   /* FILL only */
        }
    }
    cv_blit(0, 34);
}
/* the pulsar: a neutron star whose two beams turn once a bar, flaring with the kick; rings with the snare */
static void pz_star(int32_t ox, int32_t oy)
{
    const uint16_t col = pz_col();
    const int32_t cx = 40, cy = 44;
    const uint32_t stepq8 = (uint32_t)(44100u * 60u / 4u / (uint32_t)(song.g[G_BPM] > 0 ? song.g[G_BPM] : 120)) << 8;
    const uint32_t ph = song.playing ? (uint32_t)(trk[0].seq_idx % 16u) * 16u + clamp((int32_t)(trk[0].seq_pos / (stepq8 / 16u + 1u)), 0, 15)
                                     : pz.star_ph;
    const int32_t kick = pz.flash[0], snr = pz.flash[1] > pz.flash[2] ? pz.flash[1] : pz.flash[2];
    int32_t i, len = 30 + kick * 3;
    cv_begin(80, 90, PZ_INK);
    an_ring(cx, cy, 34, 256, 1, (int32_t)ph, 1, PZ_LINE);
    if (snr) an_ring(cx, cy, 14 + (6 - snr) * 3, 256, 0, 0, 1, ux_mix(PZ_INK, col, 30 + snr * 10));
    for (i = 0; i < 2; i++) {
        const int32_t a = (int32_t)ph + i * 128, w = 7;
        const int32_t x1 = cx + len * AN_C(a - w) / 16384, y1 = cy + len * AN_S(a - w) / 16384;
        const int32_t x2 = cx + len * AN_C(a + w) / 16384, y2 = cy + len * AN_S(a + w) / 16384;
        const int32_t xm = cx + (len + 4) * AN_C(a) / 16384, ym = cy + (len + 4) * AN_S(a) / 16384;
        an_line(cx, cy, x1, y1, 1, ux_mix(PZ_INK, col, 55));
        an_line(cx, cy, x2, y2, 1, ux_mix(PZ_INK, col, 55));
        an_line(cx, cy, xm, ym, kick ? 3 : 2, col);
    }
    an_disc(cx, cy, 5 + (kick > 3 ? 2 : 0), PZ_COPY);
    an_disc(cx, cy, 3, col);
    cv_blit((uint32_t)ox, (uint32_t)oy);
}
static void pz_val(char *b, uint32_t page, uint32_t k)            /* a knob's value as shown */
{
    const track_t *A = &trk[0];
    int32_t v = 0;
    switch (page * 4u + k) {
    case 0: v = pz.swing; break;
    case 1: v = pz.dens; break;
    case 2: v = pz.rolls; break;
    case 3: v = pz.chaos; break;
    case 4: case 5: case 6: case 7: { static const uint8_t I[4] = {P_E1, P_E3, P_E4, P_E7}; v = A->p[I[k]] * 100 / 127; break; }
    case 8: {
        const int32_t st = pz_auto_pitch(pz.brk);
        str_cpy(b, pz.pitch == 64u ? "AUTO " : "", 6);
        if (st < 0) str_cpy(b + str_len(b), "-", 2); else str_cpy(b + str_len(b), "+", 2);
        fmt_int(b + str_len(b), (uint32_t)(st < 0 ? -st : st));
        return;
    }
    case 9: v = trk[2].p[P_E6] * 100 / 127; break;
    case 10: v = trk[2].p[P_E7] * 100 / 127; break;
    case 11: str_cpy(b, PZ_BRK_NAME[pz.brk % PZ_NBRK], 8); return;
    case 12: v = pz.drums * 100 / 127; break;
    case 13: v = pz.breaks * 100 / 127; break;
    case 14: v = pz.space * 100 / 127; break;
    default: v = pz.pump * 100 / 127; break;
    }
    fmt_int(b, (uint32_t)(v < 0 ? 0 : v));
}
static int32_t pz_val_bar(uint32_t page, uint32_t k)             /* 0..100 for the bar under a value */
{
    switch (page * 4u + k) {
    case 0: return pz.swing; case 1: return pz.dens; case 2: return pz.rolls; case 3: return pz.chaos;
    case 4: return trk[0].p[P_E1] * 100 / 127; case 5: return trk[0].p[P_E3] * 100 / 127;
    case 6: return trk[0].p[P_E4] * 100 / 127; case 7: return trk[0].p[P_E7] * 100 / 127;
    case 8: return ((int32_t)pz.pitch - 52) * 100 / 24; case 9: return trk[2].p[P_E6] * 100 / 127;
    case 10: return trk[2].p[P_E7] * 100 / 127; case 11: return (int32_t)pz.brk * 20;
    case 12: return pz.drums * 100 / 127; case 13: return pz.breaks * 100 / 127;
    case 14: return pz.space * 100 / 127; default: return pz.pump * 100 / 127;
    }
}
static void pz_panel(void)                                       /* band 3, right: the page or what was just turned */
{
    char b[28];
    const uint16_t col = pz_col();
    const int hot = pz.hot_ms && fm1_ms - (pz.hot_ms & ~1u) < 1400u && pz.hot_what != 20u;
    uint32_t k, on = pz.latched | pz.held_tr;
    cv_begin(160, 90, PZ_INK);
    if (hot) {
        const char *label = "";
        const uint32_t w = pz.hot_what;
        b[0] = 0;
        if (w >= 100u && w < 116u) { label = PZ_KNOB[(w - 100u) >> 2][w & 3u]; pz_val(b, (w - 100u) >> 2, (w - 100u) & 3u); }
        else if (w >= 30u && w < 38u) { label = PZ_MUTE[w - 30u]; str_cpy(b, (pz.mutes >> (w - 30u)) & 1u ? "MUTED" : "ON", 8); }
        else if (w >= 40u && w < 40u + PZ_NTRICK) { label = "TRICK"; str_cpy(b, PZ_TRICK[w - 40u], 12); }
        else switch (w) {
        case 10: label = pz.entry < PZ_NSTY ? "STYLE" : "SCENE"; pz_entry_name(b, sizeof b); break;
        case 11: label = "KIT"; str_cpy(b, pz.kit ? PZ_KITS[pz.kit].name : "STYLE", sizeof b); break;
        case 12: label = "TEMPO"; fmt_int(b, (uint32_t)song.g[G_BPM]); str_cpy(b + str_len(b), " BPM", 5); break;
        case 13: label = "GENERATE"; pz_pat_name(b, sizeof b); break;
        case 14: label = "VARY"; str_cpy(b, "MY PATTERN", sizeof b); break;
        case 15: label = song.playing ? "NEXT BAR" : "SCENE"; str_cpy(b, PZ_SCENE_L[(pz.qscene != 0xFFu ? pz.qscene : pz.scene) & 3u], sizeof b); break;
        case 16: label = "AUTO"; str_cpy(b, pz.autom ? "ON" : "OFF", 4); break;
        case 17: label = "REC"; str_cpy(b, pz.rec ? "PLAY THE PADS" : "OFF", sizeof b); break;
        case 50: label = "MEMORY"; str_cpy(b, "SAVED", sizeof b); break;
        case 51: label = "MEMORY"; str_cpy(b, "LOADED", sizeof b); break;
        case 52: label = "MEMORY"; str_cpy(b, "STOP TO SAVE", sizeof b); break;
        case 53: label = "MEMORY"; str_cpy(b, "EMPTY SLOT", sizeof b); break;
        case 54: label = "MOTION"; str_cpy(b, "CLEARED", sizeof b); break;
        case 55: label = "MEMORY"; str_cpy(b, "STOP TO LOAD", sizeof b); break;
        default: label = "UNDO"; str_cpy(b, pz.has_undo ? "SWAPPED" : "NOTHING YET", sizeof b); break;
        }
        cv_text_on(4, 4, &AF_S, label, col, PZ_INK);
        cv_text_fit(4, 20, &AF_M, b, PZ_COPY, PZ_INK, 152);
    } else {
        cv_text_on(4, 2, &AF_S, PZ_PAGE[pz.page & 3u], col, PZ_INK);
        for (k = 0; k < 4u; k++) {
            const int32_t x = 4 + (int32_t)(k & 1u) * 78, y = 18 + (int32_t)(k >> 1) * 26, v = clamp(pz_val_bar(pz.page, k), 0, 100);
            cv_text_on(x, y, &AF_S, PZ_KNOB[pz.page & 3u][k], PZ_MUTED, PZ_INK);
            pz_val(b, pz.page, k);
            cv_text_r(x + 72, y, &AF_S, b, PZ_COPY, PZ_INK);
            cv_rect(x, y + 15, 72, 2, PZ_LINE);
            cv_rect(x, y + 15, 72 * v / 100, 2, col);
        }
    }
    /* the tricks playing, REC, AUTO's section */
    {
        int32_t x = 4;
        uint32_t t;
        if (pz.rec) { cv_rrect(x, 72, 26, 14, 3, PZ_RED, PZ_INK); cv_text_on(x + 3, 73, &AF_S, "REC", PZ_INK, PZ_RED); x += 30; }
        if (pz.autom) {
            const char *nm = PZ_ARR[pz.sect].name;
            const int32_t w = text_w(&AF_S, nm) + 6;
            cv_rrect(x, 72, w, 14, 3, col, PZ_INK); cv_text_on(x + 3, 73, &AF_S, nm, PZ_INK, col); x += w + 4;
        }
        for (t = 0; t < PZ_NTRICK && x < 140; t++)
            if ((on >> t) & 1u) {
                cv_rrect(x, 72, 26, 14, 3, PZ_COPY, PZ_INK);
                cv_text_on(x + 2, 73, &AF_S, PZ_TRICK_S[t], PZ_INK, PZ_COPY);
                x += 30;
            }
    }
    cv_blit(80, 150);
}
static void pz_head(void)                                        /* band 1: the name, the pattern, the scene, the tempo */
{
    char b[28];
    const uint16_t col = pz_col();
    cv_begin(240, 34, PZ_INK);
    an_disc(10, 10, 4, PZ_COPY);
    an_line(3, 17, 17, 3, 1, col);
    cv_text_on(20, 1, &AF_S, "PULSAR", PZ_COPY, PZ_INK);
    pz_entry_name(b, sizeof b);
    cv_text_fit(66, 1, &AF_S, b, col, PZ_INK, 100);
    pz_pat_name(b, sizeof b);
    cv_text_fit(4, 17, &AF_S, b, PZ_MUTED, PZ_INK, 150);
    {   /* the scene: A B C D, the one playing filled, the one asked for framed */
        uint32_t i;
        const uint32_t sc = pz_scene_now();
        for (i = 0; i < 4u; i++) {
            const int32_t x = 160 + (int32_t)i * 9;
            static const char *const L[4] = {"A", "B", "C", "D"};
            if (i == sc) { cv_rect(x, 18, 8, 13, col); cv_text_on(x + 1, 18, &AF_S, L[i], PZ_INK, col); }
            else { if (pz.qscene == i) cv_frame(x, 18, 8, 13, col); cv_text_on(x + 1, 18, &AF_S, L[i], PZ_MUTED, PZ_INK); }
        }
    }
    cv_rrect(198, 2, 40, 28, 4, song.playing ? col : PZ_CARBON, PZ_INK);
    fmt_int(b, (uint32_t)song.g[G_BPM]);
    cv_text_on(198 + (40 - text_w(&AF_M, b)) / 2, 7, &AF_M, b, song.playing ? PZ_INK : PZ_COPY, song.playing ? col : PZ_CARBON);
    cv_rect(0, 33, 240, 1, PZ_LINE);
    cv_blit(0, 0);
}
static void pz_info_screen(void)                                 /* HOME: the controls (two pages), the credits */
{
    static const char *const P1[8] = {"PRESETS  STYLE / SCENE", "ALGORITHM  KIT", "SELECT  TEMPO", "OCT+ GENERATE  OCT- VARY",
                                      "ARP SCENE A-D  SEQ AUTO", "SCL ENV LFO GLO PAGES  FX TAP", "REC PADS+TRICKS  HOLD: CLEAR", "SAVE UNDO  HOLD: MEMORY"};
    static const char *const P2[8] = {"BLACK KEYS 1-8  PADS", "WHITE KEYS 1-8  MUTES", "KICK SNARE CLAP HATS", "PERC LAYER BREAK A B",
                                      "WHITE 9-16  STUTTER ROLL", "DRILL REVERSE TAPE FILTER", "DUB FILL  BLACK 9-11", "CRUSH WARP DROP"};
    const char *const *P = pz.info == 1u ? P1 : P2;
    int32_t i;
    cv_begin(240, 120, PZ_INK);
    cv_text_on(8, 6, &AF_M, "PULSAR", PZ_COPY, PZ_INK);
    cv_text_on(80, 9, &AF_S, pz.info == 1u ? "CONTROLS 1/3" : "KEYS 2/3", pz_col(), PZ_INK);
    for (i = 0; i < 6; i++) cv_text_on(8, 30 + i * 14, &AF_S, P[i], PZ_COPY, PZ_INK);
    cv_blit(0, 0);
    cv_begin(240, 120, PZ_INK);
    for (i = 6; i < 8; i++) cv_text_on(8, 2 + (i - 6) * 14, &AF_S, P[i], PZ_COPY, PZ_INK);
    cv_rect(8, 32, 224, 1, PZ_LINE);
    cv_text_on(8, 38, &AF_S, "DARK FUNK DURCAL DESIGN", pz_col(), PZ_INK);
    cv_text_on(8, 52, &AF_S, "BUILT AT POLARIS SOUND LAB", PZ_COPY, PZ_INK);
    cv_text_on(8, 66, &AF_S, "MERIDA, YUCATAN, MEXICO", PZ_MUTED, PZ_INK);
    cv_text_on(8, 80, &AF_S, "IG @polaris.sound.lab  YT PolarisSoundLab", PZ_MUTED, PZ_INK);
    cv_text_on(8, 93, &AF_S, "IF YOU LIKE IT, BUY ME A COFFEE", PZ_COPY, PZ_INK);
    cv_text_on(8, 105, &AF_S, "PAYPAL drophlex@gmail.com", PZ_MUTED, PZ_INK);
    cv_blit(0, 120);
}
static void pz_mem_screen(void)                                  /* MEMORY: the four slots */
{
    char b[24];
    uint32_t i;
    cv_begin(240, 120, PZ_INK);
    cv_text_on(8, 6, &AF_M, "MEMORY", PZ_COPY, PZ_INK);
    cv_text_on(96, 9, &AF_S, song.playing ? "STOP TO SAVE" : "SLOTS A-D", pz_col(), PZ_INK);
    for (i = 0; i < 4u; i++) {
        const int32_t y = 30 + (int32_t)i * 21, sel = i == (pz.slot & 3u);
        static const char *const L[4] = {"A", "B", "C", "D"};
        cv_rrect(8, y, 224, 18, 3, sel ? pz_col() : PZ_CARBON, PZ_INK);
        cv_text_on(14, y + 2, &AF_S, L[i], sel ? PZ_INK : PZ_COPY, sel ? pz_col() : PZ_CARBON);
        if (project_used(i)) project_name(i, b); else str_cpy(b, "EMPTY", 8);
        cv_text_on(34, y + 2, &AF_S, b, sel ? PZ_INK : PZ_MUTED, sel ? pz_col() : PZ_CARBON);
    }
    cv_blit(0, 0);
    cv_begin(240, 120, PZ_INK);
    cv_text_on(8, 6, &AF_S, "PRESETS / K1  SLOT", PZ_COPY, PZ_INK);
    cv_text_on(8, 22, &AF_S, "OCT+  SAVE HERE", PZ_COPY, PZ_INK);
    cv_text_on(8, 38, &AF_S, "OCT-  LOAD IT", PZ_COPY, PZ_INK);
    cv_text_on(8, 54, &AF_S, "SAVE  BACK", PZ_COPY, PZ_INK);
    cv_text_on(8, 76, &AF_S, "SOUNDS, PATTERN, KNOBS AND", PZ_MUTED, PZ_INK);
    cv_text_on(8, 90, &AF_S, "RECORDED TRICKS: ALL OF IT", PZ_MUTED, PZ_INK);
    cv_blit(0, 120);
}
static void pz_setup_screen(void)                                /* HOME 3: SETUP */
{
    static const char *const CLK[3] = {"INT", "USB", "TRS"};
    static const char *const MIN[2] = {"USB", "TRS"};
    const char *v[4];
    static const char *const K[4] = {"K1 CLOCK", "K2 MIDI OUT", "K3 MIDI IN", "USB AUDIO"};
    int32_t i;
    v[0] = CLK[song.g[G_CLOCK] % 3]; v[1] = pz.midi_out ? "ON" : "OFF"; v[2] = MIN[song.g[G_MIDI] & 1]; v[3] = "ON";
    cv_begin(240, 120, PZ_INK);
    cv_text_on(8, 6, &AF_M, "SETUP", PZ_COPY, PZ_INK);
    cv_text_on(80, 9, &AF_S, "3/3", pz_col(), PZ_INK);
    for (i = 0; i < 4; i++) {
        cv_text_on(8, 32 + i * 20, &AF_S, K[i], PZ_MUTED, PZ_INK);
        cv_text_r(232, 32 + i * 20, &AF_S, v[i], PZ_COPY, PZ_INK);
    }
    cv_blit(0, 0);
    cv_begin(240, 120, PZ_INK);
    cv_text_on(8, 4, &AF_S, "CLOCK USB: FOLLOWS YOUR DAW", PZ_COPY, PZ_INK);
    cv_text_on(8, 18, &AF_S, "MIDI OUT: THE PATTERN AS MIDI", PZ_COPY, PZ_INK);
    cv_text_on(8, 32, &AF_S, "KIT A CH10  KIT B CH11", PZ_MUTED, PZ_INK);
    cv_text_on(8, 46, &AF_S, "BREAK A CH12  BREAK B CH13", PZ_MUTED, PZ_INK);
    cv_text_on(8, 64, &AF_S, "USB AUDIO: RECORD IT IN YOUR DAW", PZ_COPY, PZ_INK);
    cv_text_on(8, 84, &AF_S, "YOUR BREAKS: SEND THEM WITH", PZ_MUTED, PZ_INK);
    cv_text_on(8, 98, &AF_S, "THE EDITOR TO USR1-3", PZ_MUTED, PZ_INK);
    cv_blit(0, 120);
}
static void pz_draw(void)
{
    const int32_t cur = song.playing ? (int32_t)(trk[0].seq_idx % 16u) : -1;
    const int hot = pz.hot_ms && fm1_ms - (pz.hot_ms & ~1u) < 1400u;
    uint32_t sig = (uint32_t)(cur + 1) * 3u + pz.entry * 7u + pz.pat * 11u + pz.kit * 13u + pz.scene * 17u + pz.qscene * 19u + pz.page * 23u +
                   pz.info * 29u + (uint32_t)song.g[G_BPM] * 37u + lang_es * 41u + (uint32_t)hot * 43u + pz.hot_what * 47u + (uint32_t)song.playing * 53u +
                   pz.mine * 59u + pz.mutes * 61u + (pz.latched | pz.held_tr) * 67u + pz.rec * 71u + pz.autom * 73u + pz.sect * 79u + pz.epoch * 83u +
                   pz.swing * 89u + pz.dens * 97u + pz.rolls * 101u + pz.chaos * 103u + pz.pitch * 107u + pz.brk * 109u + pz.drums * 113u +
                   pz.breaks * 127u + pz.space * 131u + pz.pump * 137u + pz.gen * 139u, k;
    for (k = 0; k < 4u; k++) sig = sig * 31u + (uint32_t)trk[0].p[P_E1 + k] + (uint32_t)trk[0].p[P_E7] * 3u + (uint32_t)trk[2].p[P_E6 + (k & 1u)] * 5u;
    for (k = 0; k < 9u; k++) sig = sig * 3u + (pz.flash[k] != 0u);
    if (ux.mono || ux.light) { ux.mono = 0; ux.light = 0; ux.gen++; }   /* PULSAR's own colours, whatever Felucca's palette */
    if (!scr_frame()) return;
    sig = sig * 7u + pz.mem * 151u + pz.slot * 157u + pz.midi_out * 163u + (uint32_t)song.g[G_CLOCK] * 167u + (uint32_t)song.g[G_MIDI] * 173u;
    for (k = 0; k < 16u; k++) sig = sig * 5u + pz.motion[k];
    if (pz.mem || pz.info) {
        if (sig != pz.sig || ui.force) {
            pz.sig = sig; ui.force = 0;
            if (pz.mem) pz_mem_screen(); else if (pz.info == 3u) pz_setup_screen(); else pz_info_screen();
            scr_shown();
        }
        return;
    }
    if (!song.playing) pz.star_ph = (uint8_t)(pz.star_ph + 1u);
    if (sig != pz.sig || ui.force) {
        pz.sig = sig;
        ui.force = 0;
        pz_head();
        pz_grid(cur);
        pz_panel();
    }
    {
        static uint8_t fr;
        if ((fr++ & 1u) == 0u) pz_star(0, 150);                    /* every other frame: it turns */
    }
    scr_shown();
}
static void pz_leds(void)                                        /* PLAY green; the page lit; REC; SEQ with AUTO; ARP with a scene asked */
{
    uint8_t nl[FM1_NCOL] = {0}, nd[FM1_NCOL] = {0};
    uint32_t c, k;
    static uint8_t ready;
    if (fm1_led_anim_on()) return;
    if (!ready) { led_pos_init(); ready = 1; }
    led_put(nl, panel.btn[B_SCL], pz.page == PZ_GROOVE);
    led_put(nl, panel.btn[B_ENV], pz.page == PZ_KITP);
    led_put(nl, panel.btn[B_LFO], pz.page == PZ_BREAKP);
    led_put(nl, panel.btn[B_GLO], pz.page == PZ_MIX);
    led_put(nl, panel.btn[B_REC], pz.rec != 0u);
    led_put(nl, panel.btn[B_SEQ], pz.autom != 0u);
    led_put(nl, panel.btn[B_ARP], pz.qscene != 0xFFu || pz.scene != 0u);
    led_put(nl, panel.btn[B_HOME], pz.info != 0u);
    led_put(nl, panel.btn[B_SAVE], pz.mem != 0u);
    led_put(nl, panel.btn[B_FX], song.playing && (trk[0].seq_idx & 3u) == 0u);
    for (k = 0; k < NB; k++) led_put(nd, panel.btn[k], 1);
    if (song.playing) { led_clear(nd, panel.btn[B_PLAY]); nl[LED_PLAY_GREEN >> 3] |= (uint8_t)(1u << (LED_PLAY_GREEN & 7u)); }
    for (c = 0; c < FM1_NCOL; c++) { fm1_led_dim[c] = nd[c]; fm1_led_breath[c] = 0; fm1_led_mid[c] = 0; fm1_led[c] = nl[c]; }
}
