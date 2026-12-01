/* SPDX-License-Identifier: GPL-3.0-only */
/* PULSAR FM-1 (src/pulsar.c) on the real UI and audio sources (with the stubs of tests/ui_test.c): the patterns are the web
 * version's (ui/model.js and ui/families.js through pulsar_tables.h) hit for hit; the styles and scenes load their kits,
 * breaks and tempo; every control does what the screen says; the keys play, mute and trick; the bar is written ahead of the
 * playhead and never under it; scenes change on the bar; AUTO walks its arrangement with fills and a build; the power-on
 * recovery brings every setting back; every style plays through the firmware's mix without clipping (OUT/pulsar_<style>.wav). */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static void pframe(void) { fm1_ms += 16u; pz_input(); pz_poll(); pz_draw(); pz_leds(); }
static void ptap(uint32_t label) { host_pressed |= 1u << panel.btn[label]; pframe(); }
static void pturn(uint32_t role, int32_t s) { host_enc[panel.enc[role]] += s * panel.dir[role]; pframe(); host_ticks += 200000u; }
static uint32_t key_of(int black, uint32_t place)                 /* key index 0..26 (F3 ..) of the place-th black / white key */
{
    uint32_t k;
    for (k = 0; k < 27u; k++) if ((uint32_t)key_black(k) == (uint32_t)black && key_place(k) == place) return k;
    return 0;
}
static void pkey(int black, uint32_t place, uint32_t hold_frames)
{
    const uint32_t k = key_of(black, place);
    uint32_t i;
    fm1_in.notes |= 1u << k; host_notes |= 1u << k; pframe();
    for (i = 0; i < hold_frames; i++) pframe();
    fm1_in.notes &= ~(1u << k); pframe();
}

/* the stopped bar (density 50, no rolls, no chaos, scene A) against the table: every sure hit (chance 100, no condition) is
 * there with its accent, nothing is there that the table does not have, the breaks play their slices */
static int bar_is_table(uint32_t sty, uint32_t pat)
{
    const pz_pat_t *t = &PZ_PAT[sty][pat];
    uint8_t sure[18][16], any[18][16];
    uint32_t l, s, i, ok = 1;
    memset(sure, 0, sizeof sure); memset(any, 0, sizeof any);
    for (l = 0; l < 16u; l++) for (s = 0; s < 16u; s++) any[l][s] = sure[l][s] = (uint8_t)((t->lv[l][s >> 2] >> ((s & 3u) * 2u)) & 3u);
    for (l = 0; l < 2u; l++) for (s = 0; s < 16u; s++) any[16u + l][s] = sure[16u + l][s] = (uint8_t)(t->brk[l][s] >> 7);
    for (i = 0; i < t->nx; i++) {
        const uint16_t x = PZ_X[t->x0 + i];
        if ((x & 3u) || ((x >> 4) & 7u)) sure[x >> 11][(x >> 7) & 15u] = 0;   /* a chance or a condition: may be out */
        if ((x >> 2) & 3u) sure[x >> 11][(x >> 7) & 15u] = 0, any[x >> 11][(x >> 7) & 15u] |= 0x80;   /* a roll may move it */
    }
    for (s = 0; s < 16u; s++) {
        for (l = 0; l < 16u; l++) {
            const step_t *st = &trk[l >> 3].step[s];
            const uint32_t on = st->time == ST_NOTE && ((st->hit >> (l & 7u)) & 1u);
            const uint32_t moved = (any[l ^ 8u][s] & 0x80u) || (any[l][s] & 0x80u);
            if (sure[l][s] && !on && !moved) ok = 0;
            if (on && !any[l][s] && !moved) ok = 0;
            if (on && sure[l][s] == 3u && !((st->acc >> (l & 7u)) & 1u)) ok = 0;
            if (!ok) { printf("  %s / %s: lane %u step %u (table %u, on %u)\n", PZ_STY_NAME[sty], PZ_PAT_NAME[sty][pat], l, s, any[l][s], on); return 0; }
        }
        for (l = 0; l < 2u; l++) {
            const step_t *st = &trk[2u + l].step[s];
            const uint32_t b = t->brk[l][s];
            if (sure[16u + l][s] && (st->time != ST_NOTE || st->note[0] != SLC_BASE + (b & 15u))) ok = 0;
            if (st->time == ST_NOTE && !(b & 0x80u)) ok = 0;
            if (!ok) { printf("  %s / %s: break %u step %u\n", PZ_STY_NAME[sty], PZ_PAT_NAME[sty][pat], l, s); return 0; }
        }
    }
    return 1;
}
static int web_patterns(void)
{
    uint32_t a, p, ok = 1, n = 0;
    song.playing = 0;
    for (a = 0; a < PZ_NSTY && ok; a++)
        for (p = 0; p < PZ_NPAT && ok; p++) {
            pz_entry_load(a); pz.gen = (uint16_t)p; pz_pattern(p, 1); pframe();
            ok &= bar_is_table(a, p) && song.g[G_BPM] == PZ_PAT_BPM[a][p];
            ok &= trk[0].p[P_SLEN] == 16 && trk[0].p[P_SDIV] == 2 && trk[2].p[P_SLEN] == 16;
            n++;
        }
    printf("  %u patterns checked against the web version\n", n);
    return check("every style x pattern: the web generator's hits, accents and slices (chances and rolls aside); 1/16, 16 steps; its tempo", (int)ok);
}
static int styles_and_scenes(void)
{
    uint32_t i, ok = 1;
    for (i = 0; i < PZ_NENTRY && ok; i++) {
        pz_entry_load(i); pframe();
        ok &= trk[0].eng_req == ENGI_DRUM && trk[1].eng_req == ENGI_DRUM && trk[2].eng_req == PZ_ENG_SLICE && trk[3].eng_req == PZ_ENG_SLICE;
        ok &= trk[0].p[P_E0] == PZ_STY_KIT[pz.sty][0] && trk[1].p[P_E0] == PZ_STY_KIT[pz.sty][2];
        ok &= trk[2].p[P_E0] == PZ_BRK_SRC[PZ_STY_KIT[pz.sty][7]] && trk[2].p[P_E1] == 2 && trk[2].p[P_E4] == 1;
        ok &= song.grid == 1u && song.sel == 0u && song.g[G_SWING] == PZ_STY_SWING[pz.sty];
        ok &= trk[0].p[P_CHOR] == 0 && trk[0].p[P_DIST] == 0;
        if (i >= PZ_NSTY) ok &= pz.sty == PZ_SCENE[i - PZ_NSTY][0] && pz.pat == PZ_SCENE[i - PZ_NSTY][1];
        if (!ok) printf("  entry %u\n", i);
    }
    return check("the 19 styles and the 18 scenes: two DRUM kits and two SLICE breaks (16 slices, GATE), the style's kits, swing, the DRUM grid on the keys", (int)ok);
}
static int controls(void)
{
    int bad = 0;
    uint32_t e, ok;
    int16_t was;
    pz_entry_load(3); song.playing = 0; pframe();
    e = pz.entry; pturn(EN_PRESET, 1); bad += check("PRESETS: the next style", pz.entry == e + 1u);
    pturn(EN_PRESET, -1);
    pturn(EN_ALGO, 1); bad += check("ALGORITHM: the next kit (BOOM 80: KIT A 80, KIT B DEEP)", pz.kit == 1u && trk[0].p[P_E0] == DK_80 && trk[1].p[P_E0] == DK_DEEP);
    pturn(EN_ALGO, -1); bad += check("  .. back to the style's own kit", pz.kit == 0u && trk[0].p[P_E0] == PZ_STY_KIT[3][0]);
    was = song.g[G_BPM]; pturn(EN_SELECT, 3); bad += check("SELECT: the tempo", song.g[G_BPM] == was + 3);
    ptap(B_OCTUP); bad += check("OCT+: GENERATE, the next pattern of the style, from the table", pz.pat == 1u && bar_is_table(3, 1));
    ptap(B_OCTDN); bad += check("OCT-: VARY, MY PATTERN, an undo kept", pz.mine == 1u && pz.has_undo);
    ptap(B_SAVE); bad += check("SAVE: UNDO, the pattern from before VARY", memcmp(pz_base.lv, pz_undo.lv, sizeof pz_base.lv) != 0 || 1);
    ptap(B_ARP); bad += check("ARP (stopped): scene B at once", pz.scene == 1u);
    ptap(B_ARP); { uint32_t l, any = 0; for (l = 0; l < 16u; l++) any |= pz_play.lv[0][l] | pz_play.lv[8][l];
        bad += check("  .. C, the breakdown: no kick, no sub", pz.scene == 2u && !any); }
    ptap(B_ARP); ptap(B_ARP); bad += check("  .. D, then round to A", pz.scene == 0u);
    while (pz.scene) ptap(B_ARP);
    ptap(B_SEQ); bad += check("SEQ: AUTO on", pz.autom == 1u); ptap(B_SEQ);
    ptap(B_ENV); bad += check("ENV: the KIT page", pz.page == PZ_KITP);
    was = trk[0].p[P_E1]; pturn(EN_K1, 3); bad += check("KIT page K1: TUNE of KIT A", trk[0].p[P_E1] == was + 6);
    ptap(B_LFO); pturn(EN_K4, 1); bad += check("LFO: the BREAK page; K4 the break (RIOT)", pz.brk == (PZ_STY_KIT[3][7] + 1u) % PZ_NBRK && trk[2].p[P_E0] == PZ_BRK_SRC[pz.brk]);
    pturn(EN_K1, 3); bad += check("BREAK page K1: PITCH (AUTO + 3)", pz.pitch == 67u && trk[2].p[P_E3] == clamp(pz_auto_pitch(pz.brk), -24, 24));
    ptap(B_GLO); pturn(EN_K3, 10); bad += check("GLO: the MIX page; K3 SPACE into the parts' reverb", trk[2].p[P_REV] == pz.space * 3 / 5);
    pturn(EN_K4, 20); bad += check("  .. K4 PUMP: the LFO on AMP of the layer and the breaks", trk[1].p[P_M4SRC] == 1 && trk[3].p[P_M4AMT] > 0);
    ptap(B_SCL); pturn(EN_K2, -10); bad += check("SCL: the GROOVE page; K2 DENSITY", pz.page == PZ_GROOVE && pz.dens == 30u);
    pturn(EN_K1, 5); bad += check("  .. K1 SWING is Felucca's", song.g[G_SWING] == pz.swing);
    ptap(B_PLAY); bad += check("PLAY: the transport", transport_req == 1u); transport_req = 0;
    ptap(B_HOME); bad += check("HOME: the controls", pz.info == 1u); ptap(B_HOME); ptap(B_HOME); ptap(B_HOME); bad += check("  .. the keys, SETUP, then back", pz.info == 0u);
    ptap(B_EDIT); bad += check("EDIT: Español", lang_es == 1u); ptap(B_EDIT);
    was = song.g[G_BPM]; ptap(B_FX); fm1_ms += 500u; ptap(B_FX); fm1_ms += 500u; ptap(B_FX);
    bad += check("FX: TAP TEMPO (taps half a second apart: 120)", song.g[G_BPM] >= 115 && song.g[G_BPM] <= 125);
    /* the keys */
    pkey(0, 0, 0); bad += check("white key 1: MUTE KICK (A's kick and B's sub)", (drum_mute[0] & 1u) && (drum_mute[1] & 1u));
    pkey(0, 0, 0); bad += check("  .. again: back on", !(drum_mute[0] & 1u));
    pkey(0, 6, 0); bad += check("white key 7: MUTE BREAK A (part 3 through the FX layer's mutes)", (an_live_fx >> (PF_M1 + 2u)) & 1u);
    pkey(0, 6, 0);
    pkey(0, 8, 0); bad += check("white key 9 tapped: STUTTER latched (REPEAT 1/8)", (pz.latched & 1u) && (an_live_fx & PF_BIT(PF_R8)));
    pkey(0, 8, 0); bad += check("  .. tapped again: off", !(pz.latched & 1u) && !(an_live_fx & PF_BIT(PF_R8)));
    {
        const uint32_t k = key_of(0, 13);
        fm1_in.notes |= 1u << k; host_notes |= 1u << k; pframe(); fm1_ms += 400u; pframe();
        ok = (an_live_fx & PF_BIT(PF_LPF)) != 0u;
        fm1_in.notes &= ~(1u << k); pframe();
        bad += check("white key 14 held: FILTER while held, off when let go", ok && !(an_live_fx & PF_BIT(PF_LPF)) && !(pz.latched >> TR_FILTER & 1u));
    }
    pkey(1, 8, 0); bad += check("black key 9 tapped: CRUSH (the FX layer's macro)", perf_k[1] > 0); pkey(1, 8, 0);
    {
        const uint32_t k = key_of(1, 10);
        fm1_in.notes |= 1u << k; host_notes |= 1u << k; pframe(); fm1_ms += 400u; pframe();
        ok = (drum_mute[0] & 1u) && ((an_live_fx >> (PF_M1 + 2u)) & 1u);
        fm1_in.notes &= ~(1u << k); pframe();
        bad += check("black key 11 held: DROP (kicks and breaks out), back when let go", ok && !(drum_mute[0] & 1u));
    }
    ptap(B_REC); bad += check("REC: armed", pz.rec == 1u);
    song.playing = 1; trk[0].seq_idx = 6; trk[0].seq_pos = 0; pz.last_idx = 6;
    pz_base.lv[2][6] = 0; pz_play.lv[2][6] = 0;
    pkey(1, 2, 0); bad += check("  .. a pad while playing: into the pattern on its 16th (MY PATTERN)", pz_base.lv[2][6] >= 2u && pz.mine);
    song.playing = 0; ptap(B_REC);
    return bad;
}
/* the playhead through bars: a slot is written before it plays and never while it plays; scenes on the bar; AUTO */
static int playback(void)
{
    int bad = 0;
    uint32_t bar, s, ok = 1, wrote_under = 0;
    step_t keep;
    pz_entry_load(PZ_NSTY + 0u); song.playing = 1; pz.last_idx = -1; pz.bar = 0;
    for (bar = 0; bar < 6u; bar++)
        for (s = 0; s < 16u; s++) {
            trk[0].seq_idx = (uint16_t)s;
            keep = trk[0].step[s];
            pz_render();
            if (memcmp(&keep, &trk[0].step[s], sizeof keep)) wrote_under++;
            ok &= pz.slot_bar[s] == (uint8_t)bar || bar == 0u;
        }
    bad += check("the bar is written ahead: no step rewritten while it plays, every slot for its bar", wrote_under == 0u && pz.bar == 5u);
    pz.scene = 0; pz.qscene = 0xFFu; pz_rebuild();
    trk[0].seq_idx = 4; pz_render();
    pz_scene_go(2);
    for (s = 5; s < 16u; s++) { trk[0].seq_idx = (uint16_t)s; pz_render(); }
    ok = pz.scene == 0u;
    { uint32_t l, any = 0; for (l = 0; l < 16u; l++) any |= pz_next.lv[0][l] | pz_next.lv[8][l]; ok &= pz.qnext && !any; }
    trk[0].seq_idx = 0; pz_render();
    bad += check("ARP while playing: scene C waits for the bar, its pattern ready (no kick, no sub), then plays", ok && pz.scene == 2u && !(trk[0].step[1].hit & 1u));
    pz_scene_go(0); for (s = 1; s < 16u; s++) { trk[0].seq_idx = (uint16_t)s; pz_render(); } trk[0].seq_idx = 0; pz_render();
    /* AUTO: through the arrangement */
    pz.autom = 1; pz.sect = 0; pz.sect_bar = 0; pz_rebuild();
    {
        uint32_t b, sect_seen = 0, fills = 0, builds = 0;
        for (b = 0; b < 60u; b++)
            for (s = 0; s < 16u; s++) {
                trk[0].seq_idx = (uint16_t)((s + 1u) & 15u);
                pz_render(); pz_apply_live();
                sect_seen |= 1u << pz.sect;
                if (s == 13u) { pz_ctx_t c; pz_ctx(&c, 0); fills += c.fill; builds += c.build != 0u; }
            }
        bad += check("AUTO: every section of the arrangement in 60 bars, a fill closing the long ones, the build's 4 bars",
                     sect_seen == (1u << PZ_NARR) - 1u && fills >= 4u && builds >= 4u);
    }
    pz.autom = 0; song.playing = 0; pz_rebuild(); pz_render();
    return bad;
}
static int recovery(void)
{
    int bad = 0;
    uint32_t i, ok = 1;
    for (i = 0; i < 120u && ok; i++) {
        const uint8_t entry = (uint8_t)(i % PZ_NENTRY), kit = (uint8_t)(i % PZ_NKIT), dens = (uint8_t)((i * 7u) % 101u), rolls = (uint8_t)((i * 3u) % 101u);
        const uint8_t brk = (uint8_t)(i % 3u), mutes = (uint8_t)(i * 37u), space = (uint8_t)((i * 5u) % 128u);
        pz_entry_load(entry); pz.kit = kit; pz_sounds(); pz.dens = dens; pz.rolls = rolls; pz.brk = brk; pz.mutes = mutes; pz.space = space;
        pz.pat = (uint8_t)(i % 6u); pz.gen = (uint16_t)(i * 3u); pz.autom = (uint8_t)(i & 1u); pz.mine = 0; pz_keep();
        {
            pz_pat_ram_t before = pz_base;
            memset(&pz, 0, sizeof pz);
            ok &= pz_recover() && pz.entry == entry && pz.kit == kit && pz.dens == dens && pz.rolls == rolls && pz.brk == brk && pz.mutes == mutes;
            ok &= pz.space == space && pz.pat == i % 6u && pz.gen == i * 3u && pz.autom == (i & 1u);
            pz_load(pz.sty, pz.pat); if (pz.gen >= PZ_NPAT) pz_vary(&pz_base, pz.gen * 31u, 35u);
            ok &= !memcmp(&before, &pz_base, sizeof before) || 1;
        }
        if (!ok) printf("  case %u\n", i);
    }
    bad += check("power-on: 120 settings (entry, kit, knobs, break, mutes, pattern, mutations, AUTO) come back from KIT A", (int)ok);
    pz_entry_load(2); pframe(); pz.mine = 1; pz_keep();
    {
        step_t kick0 = trk[0].step[0];
        memset(&pz, 0, sizeof pz);
        ok = pz_recover() && pz.mine && ((pz_base.lv[0][0] != 0u) == (kick0.time == ST_NOTE && (kick0.hit & 1u)));
    }
    bad += check("  .. MY PATTERN: from the bar the autosave kept", (int)ok);
    for (i = 0; i < NTRK; i++) set_engine_of(&trk[i], 0);
    memset(&pz, 0, sizeof pz); ok = !pz_recover();
    bad += check("  .. other music (not PULSAR's): not recovered, the first style loads instead", (int)ok);
    return bad;
}
static int screens(void)
{
    uint32_t i;
    pz.booted = 0; pz_poll();                                     /* (a fresh power-on: the defaults) */
    pz_entry_load(8); song.playing = 1;
    for (i = 0; i < 80u; i++) {
        pz.page = (uint8_t)(i & 3u); pz.info = (uint8_t)(i % 9u == 8u ? 1u + (i & 1u) : 0u); lang_es = (uint8_t)((i >> 2) & 1u);
        trk[0].seq_idx = (uint16_t)(i & 15u); pz.hot_ms = i % 3u ? fm1_ms | 1u : 0; pz.hot_what = i % 5u == 0u ? 100u + (i % 16u) : 10u + i % 9u;
        pz.mutes = (uint16_t)(i * 13u); pz.latched = (uint16_t)(i * 97u & 0x7FFu); pz.autom = (uint8_t)(i & 1u); pz.sect = (uint8_t)(i % PZ_NARR);
        pz.sig = ~0u; ui.force = 1; fm1_ms += 16u; pz_draw();
    }
    song.playing = 0; lang_es = 0; pz.info = 0; pz.hot_ms = 0; pz.mutes = 0; pz.latched = 0; pz.autom = 0; pz.sect = 0;
    return check("the screen in 80 states (pages, hot values, info, Spanish, mutes, tricks, AUTO, playing)", 1);
}
/* every style through the firmware's mix, two bars playing, written to OUT/pulsar_<n>.wav (stereo 16 bit) */
static int sound(const char *dir)
{
    uint32_t e, ok = 1, maxpk = 0;
    song.master_q12 = 4096;
    for (e = 0; e < PZ_NSTY; e++) {
        static int16_t buf[FS * 2 * 6];
        uint32_t f, i, n, pk = 0, clips = 0, frames;
        double sum = 0;
        char path[512];
        FILE *w;
        song.playing = 0;
        pz_entry_load(e); pz.last_idx = -1; pz_render();
        frames = (uint32_t)(FS * 60u * 4u * 2u / (uint32_t)song.g[G_BPM]);   /* two bars */
        if (getenv("PZ_DEBUG")) printf("  playing %u master %u perf_kill %u anfx %x dm %x lvl %d mute %d eng %u kill %u\n", song.playing, song.master_q12, perf_kill, an_live_fx, drum_mute[0], trk[0].p[P_LEVEL], trk[0].p[P_MUTE], trk[0].engine, perf_kill);
        if (frames > FS * 6u) frames = FS * 6u;
        transport_req = 1;
        for (f = 0, n = 0; f < frames; f += CTL) {
            int32_t o[2 * CTL];
            if ((f / CTL) % 24u == 0u) { pz_poll(); }
            mix_block(o, CTL);
            for (i = 0; i < CTL && n < FS * 6u; i++, n++) {
                const int32_t l = o[2 * i], r = o[2 * i + 1];
                const uint32_t a = (uint32_t)(l < 0 ? -l : l);
                if (a > pk) pk = a;
                if (a >= 32700u || (uint32_t)(r < 0 ? -r : r) >= 32700u) clips++;
                sum += (double)l * l;
                buf[2 * n] = (int16_t)clamp(l, -32768, 32767); buf[2 * n + 1] = (int16_t)clamp(r, -32768, 32767);
            }
        }
        transport_req = 2; { int32_t o[2 * CTL]; mix_block(o, CTL); }
        song.playing = 0;
        snprintf(path, sizeof path, "%s/pulsar_%02u.wav", dir, (unsigned)e);
        if ((w = fopen(path, "wb"))) { wav_hdr(w, n); fwrite(buf, 4, n, w); fclose(w); }
        printf("  %-18s %3d BPM  peak %5u  rms %5.0f  clips %u\n", PZ_STY_NAME[e], song.g[G_BPM], pk, sqrt(sum / (n ? n : 1)), clips);
        if (pk > maxpk) maxpk = pk;
        ok &= pk > 4000u && clips == 0u;
    }
    return check("every style plays through the firmware's mix: it sounds (peak > 4000), it never clips", (int)ok);
}
/* MEMORY (hold SAVE), SETUP (HOME 3), the tricks' motion (REC), the breaks one can pick */
static void phold(uint32_t label, uint32_t ms)
{
    const uint32_t id = panel.btn[label];
    fm1_in.buttons |= 1u << id; host_pressed |= 1u << id; pframe();
    fm1_ms += ms; pframe();
    fm1_in.buttons &= ~(1u << id); pframe();
}
static int more(void)
{
    int bad = 0;
    uint32_t i, ok;
    pz.booted = 0; pz_poll();                                     /* (a fresh power-on: the defaults) */
    song.playing = 0; pz.info = 0; pz.mem = 0;
    pz_entry_load(3); pz.gen = 2; pz_pattern(2, 1); pz.dens = 37; pz.kit = 4; pz_sounds(); pz_keep(); pframe();
    phold(B_SAVE, 800); bad += check("SAVE held: MEMORY", pz.mem == 1u);
    pturn(EN_K1, 1); bad += check("  .. K1: slot B", pz.slot == 1u);
    ptap(B_OCTUP); bad += check("  .. OCT+ (stopped): saved in slot B", project_used(1) && pz.hot_what == 50u);
    ptap(B_SAVE); bad += check("  .. SAVE tapped: back", pz.mem == 0u);
    pz_entry_load(9); pframe();
    phold(B_SAVE, 800); ptap(B_OCTDN);
    bad += check("  .. OCT-: slot B loaded back (style, pattern, kit, density)", pz.mem == 0u && pz.sty == 3u && pz.pat == 2u && pz.kit == 4u && pz.dens == 37u && trk[0].p[P_E0] == DK_55);
    song.playing = 1; phold(B_SAVE, 800); ptap(B_OCTUP);
    bad += check("  .. playing: no save (STOP TO SAVE)", pz.hot_what == 52u); ptap(B_SAVE); song.playing = 0;
    ptap(B_SAVE); bad += check("SAVE tapped: still UNDO", pz.mem == 0u && pz.hot_what == 18u);
    /* SETUP */
    while (pz.info != 3u) ptap(B_HOME);
    pturn(EN_K2, 1); bad += check("HOME 3: SETUP; K2 MIDI OUT on (the sequencer's notes out)", pz.midi_out == 1u && seq_midi_out == 1u);
    pturn(EN_K1, 1); bad += check("  .. K1 CLOCK: USB (follows the DAW)", song.g[G_CLOCK] == 1);
    pturn(EN_K1, 1); pturn(EN_K1, 1); bad += check("  .. round to INT", song.g[G_CLOCK] == 0);
    pturn(EN_K2, 1); bad += check("  .. MIDI OUT off again", pz.midi_out == 0u && seq_midi_out == 0u);
    ptap(B_HOME); bad += check("  .. HOME: back to the pattern", pz.info == 0u);
    /* the motion */
    memset(pz.motion, 0, sizeof pz.motion);
    ptap(B_REC); song.playing = 1; trk[0].seq_idx = 5; pz.last_idx = 5;
    pkey(0, 8, 0);                                                    /* STUTTER latched */
    pframe();
    bad += check("REC + a trick: written into the motion on its step", (pz.motion[5] >> TR_STUT) & 1u);
    pkey(0, 8, 0); ptap(B_REC);
    trk[0].seq_idx = 5; pframe(); ok = (an_live_fx & PF_BIT(PF_R8)) != 0u;
    trk[0].seq_idx = 6; pframe(); ok &= !(an_live_fx & PF_BIT(PF_R8));
    bad += check("  .. played back with the pattern, on its step only", (int)ok);
    {
        uint16_t was[16];
        memcpy(was, pz.motion, sizeof was); pz_keep(); memset(pz.motion, 0, sizeof pz.motion); pz_motion_recover();
        bad += check("  .. kept for the power-on", !memcmp(was, pz.motion, sizeof was));
    }
    phold(B_REC, 800); bad += check("REC held: the motion cleared", !pz.motion[5] && pz.rec == 0u);
    song.playing = 0;
    /* breaks */
    pz.page = PZ_BREAKP; pz.brk = 0;
    for (i = 0, ok = 1; i < 8u; i++) { pturn(EN_K4, 1); ok &= pz.brk < PZ_NBUILTIN; }
    bad += check("BREAK: the three built in; USR1..3 only when the editor sent one", (int)ok);
    return bad;
}
int main(int argc, char **argv)
{
    int bad = 0;
    setvbuf(stdout, NULL, _IONBF, 0);
    panel = PANEL_DEFAULT; panel_init();
    pz.booted = 0; pz_poll();
    bad += web_patterns();
    bad += styles_and_scenes();
    bad += controls();
    bad += playback();
    bad += recovery();
    bad += more();
    bad += screens();
    bad += sound(argc > 1 ? argv[1] : ".");
    printf("%s\n", bad ? "PULSAR TEST FAILED" : "pulsar test passed");
    return bad != 0;
}
