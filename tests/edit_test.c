/* SPDX-License-Identifier: GPL-3.0-only */
/* The editor's protocol (kit_edit.h, pochwerk_edit.h) and the MIDI CCs against the whole firmware, run as the browser
 * runs it (web/host_web.c): what the page asks, what it hears of the panel, what is refused, what is kept.
 *   cc -O1 -DDINGHY_HOST -DFM1_WEB -Ifirmware/hal -Ifirmware/src -Ifirmware/gen -o build/host/edit_test tests/edit_test.c */
#include "../firmware/src/pochwerk.c"
int printf(const char *, ...);

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static uint8_t rep[WEB_SX];                     /* the last reply */
static uint32_t cell[EC_N], pushes, push_gap, push_next;
static uint32_t rep_n;

static void ms(uint32_t n) { while (n--) web_render(45); }   /* (~1 ms) */
static void drain(void)
{
    uint32_t n, i;
    while ((n = web_sx_out()) != 0u) {
        CHECK(sx_buf[0] == 0xF0 && sx_buf[n - 1u] == 0xF7);
        for (i = 1; i + 1u < n; i++) CHECK(sx_buf[i] < 0x80u);
        if (sx_buf[4] != 5u) { memcpy(rep, sx_buf, n); rep_n = n; continue; }
        pushes++;
        if (sx_buf[5] != push_next) push_gap++;
        push_next = (sx_buf[5] + 1u) & 127u;
        for (i = 6; i + 3u < n; i += 3u) cell[sx_buf[i]] = sx_buf[i + 1u] | (uint32_t)sx_buf[i + 2u] << 7;
    }
}
static uint32_t ask(uint32_t cmd, uint32_t seq, const uint8_t *d, uint32_t n)   /* -> the reply's length, 0 = none */
{
    uint8_t *b = web_sx_buf();
    b[0] = 0xF0; b[1] = 0x7D; b[2] = 'E'; b[3] = 'D'; b[4] = (uint8_t)cmd; b[5] = (uint8_t)seq;
    memcpy(b + 6, d, n);
    b[6 + n] = 0xF7;
    rep_n = 0;
    CHECK(web_sx_in(7 + n));
    ms(100);                                    /* (a whole kit comes back in several CHANGED, 10 ms apart) */
    drain();
    if (rep_n) CHECK(rep[4] == cmd && rep[5] == seq);
    return rep_n;
}
static void dump(void)
{
    uint32_t i;
    CHECK(ask(1, 9, 0, 0) == 7u + 2u * EC_N);
    for (i = 0; i < EC_N; i++) cell[i] = rep[6 + 2 * i] | (uint32_t)rep[7 + 2 * i] << 7;
    push_next = 0;
}
static uint32_t set1(uint32_t i, uint32_t v)
{
    uint8_t d[3] = {(uint8_t)i, v & 127u, (uint8_t)(v >> 7)};
    return ask(2, 3, d, 3) && rep[6] == 0u;
}
static uint32_t act(uint32_t seq, uint32_t a, uint32_t arg)   /* -> rc */
{
    uint8_t d[2] = {(uint8_t)a, (uint8_t)arg};
    return ask(3, seq, d, 2) ? rep[6] : 99u;
}

/* the sequencer to the block of 32 frames: the audio ISR and the main loop without the page's buffers */
static struct { uint32_t at, pos, slot; } hl[600];
static uint32_t hn;
static void play(uint32_t frames)               /* -> the hits and rests: when (from the first), which step, which kit is heard */
{
    static int32_t o[2u * RENDER_FRAMES];
    uint32_t t, was = seq_hits, t0 = seq_now, owed = 0;
    hn = 0;
    for (t = 0; t < frames; t += RENDER_FRAMES) {
        memset(o, 0, sizeof o);
        app_audio(o, RENDER_FRAMES);
        if (seq_hits != was) { was = seq_hits; if (hn < 600u) { hl[hn].at = seq_now - RENDER_FRAMES - t0; hl[hn].pos = seq_pos; hl[hn++].slot = vp[P_CUTOFF]; } }
        for (owed += RENDER_FRAMES; owed >= 44u; owed -= 44u) { fm1_ms++; app_pass(); }
    }
    for (t = hn; t-- > 0;) hl[t].at -= hl[0].at;
}
static int near(uint32_t a, uint32_t b) { return a + 32u >= b && b + 32u >= a; }
static void press(uint32_t b) { web_button(b, 1); web_button(b, 0); ms(12); }
static void sequencer(void)
{
    const uint32_t ST = 5520;                   /* a 16th at 120 BPM (clock_quarter() / 4) */
    uint32_t i, n;
    act(1, 1, 0); act(2, 5, 1); act(3, 7, 1); set1(EC_TEMPO, 120); ms(2500);
    for (i = 0; i < 8u; i++) set1(EC_VEL + i, 100);
    CHECK(clock_quarter() / 4u == ST / 48u * 48u || near(clock_quarter() / 4u, ST));
    /* plain; swing: the off-beats at 66 % of a pair, the beats where they were */
    clock_start(); play(ST * 8u + 64u); CHECK(hn == 9u);
    for (i = 0; i < hn; i++) CHECK(near(hl[i].at, i * clock_quarter() / 4u) && hl[i].pos == i % 8u);
    CHECK(set1(EC_SWING, 16) && vswing == 16); clock_start(); play(ST * 8u + 64u); CHECK(hn == 9u);
    for (i = 0; i < hn; i++) CHECK(near(hl[i].at, i * clock_quarter() / 4u + (i & 1u ? clock_quarter() / 4u * 16u / 50u : 0u)));
    /* a ratchet of 3 on a beat fills the time up to the late off-beat; a rest after it ends it; STOP too */
    CHECK(set1(EC_ST, 2u << 3) && vst[0] == 16); set1(EC_VEL + 1, 0);
    clock_start(); play(ST * 3u / 2u); CHECK(hn == 4u && hl[2].pos == 0 && hl[3].pos == 1);
    for (i = 1; i < 4u; i++) CHECK(near(hl[i].at, i * (clock_quarter() / 4u * 66u / 50u) / 3u));
    clock_start(); play(ST / 4u); clock_stop(); play(ST * 4u); CHECK(hn == 0u);
    act(4, 2, 0); act(5, 4, 0); n = seq_hits; push(T_CUR, 0, 0, 0); play(ST); CHECK(seq_hits == n + 1u);   /* (TRIGGER: one hit) */
    push(T_STEP, 0, 127, 0); play(ST); CHECK(hn == 3u);   /* played by hand: with its ratchet */
    /* chance: 4 in 8 plays about half; hit_vel says whether it was a hit */
    for (i = 0; i < 8u; i++) { set1(EC_ST + i, 4); set1(EC_VEL + i, 100); }
    set1(EC_SWING, 0); clock_start(); n = 0;
    for (i = 0; i < 800u; i++) { hit_vel = 0; play(clock_quarter() / 128u * 32u); n += hit_vel != 0; }
    CHECK(n > 330u && n < 470u);
    clock_stop(); play(64); n = seq_hits; hit_vel = 0; act(6, 2, 3); CHECK(seq_hits == n + 1u && hit_vel);   /* by hand: always */
    /* Euclid and rotation: 3 in 8, the velocities come back; turned one later and earlier */
    for (i = 0; i < 8u; i++) { set1(EC_VEL + i, 50 + i); set1(EC_ST + i, i == 3u ? 8 : 0); }
    CHECK(act(7, 10, 3) == 0);
    for (i = n = 0; i < 8u; i++) n |= (ed_get(EC_VEL + i) != 0u) << i;
    CHECK(n == 0x49u && ed_get(EC_VEL + 3) == 53);
    CHECK(act(8, 11, 0) == 0 && ed_get(EC_VEL + 1) == 50 && ed_get(EC_VEL + 4) == 53 && ed_get(EC_ST + 4) == 8 && !ed_get(EC_ST + 3));
    CHECK(act(9, 10, 8) == 0 && ed_get(EC_VEL) == 57 && ed_get(EC_VEL + 1) == 50 && act(10, 11, 1) == 0 && ed_get(EC_VEL) == 50 && act(11, 10, 9) == 1);
    CHECK(act(12, 10, 0) == 0 && !ed_get(EC_VEL + 5) && act(13, 10, 5) == 0 && seq_count() == 5u);
    /* the extras are saved with the kit; an older firmware reads the kit alone, and its save takes them away */
    set1(EC_SWING, 9); set1(EC_ST + 7, 21); set.slot = 1;
    CHECK(act(14, 6, 1) == 0); ms(2500); ask(4, 0, 0, 0); drain(); CHECK(!ed_get(EC_SAVE));
    CHECK(act(15, 5, 2) == 0 && !ed_get(EC_SWING) && !ed_get(EC_ST + 7) && act(16, 5, 1) == 0 && ed_get(EC_SWING) == 9 && ed_get(EC_ST + 7) == 21);
    { kit_t old[8]; CHECK(!blob_load(1, old, sizeof old) && old[0].vel[0] == set.kit.vel[0]); blob_save(1, old, sizeof old); }
    CHECK(act(17, 5, 2) == 0 && act(18, 5, 1) == 0 && !ed_get(EC_SWING) && !ed_get(EC_ST + 7));
    ms(4000);
    { uint32_t sw = seq.ext.swing = 7; set_save(); memset(&seq, 0, sizeof seq); set_load(); CHECK(seq.ext.swing == sw); seq.ext.swing = 0; }

    /* the chain: kits 4 (twice), 48, 63 (4 steps of a quarter); each kit's CUTOFF tells who is heard */
    CHECK(set1(EC_CHAIN, 4 + 128) && set1(EC_CHAIN + 5, 48) && set1(EC_CHAIN + 2, 63) && seq.n == 3u);
    CHECK(ed_get(EC_CHAIN + 1) == 48 && ed_get(EC_CHAIN + 5) == 0);
    CHECK(set1(EC_CHAIN + 7, 9) && seq.n == 4u && set1(EC_CHAIN + 1, 0) && seq.n == 3u && seq.e[1].kit == 62 && seq.e[2].kit == 8);
    CHECK(set1(EC_CHAIN + 1, 48) && set1(EC_CHAIN + 2, 63) && set1(EC_CHON, 1) && !ed_get(EC_CHNOW));
    ms(20); clock_start();
    {   /* kit 4: 8 steps of a 16th, twice; kit 48: 6 of 1/8T; kit 63: 4 quarters; and round again */
        static const struct { uint8_t kit, steps, times, ticks; } W[4] = {{3, 8, 2, 6}, {47, 6, 1, 8}, {62, 4, 1, 24}, {3, 8, 2, 6}};
        uint32_t w, q = clock_quarter(), tick = 0, k = 0, t;
        play(q * 13u);
        for (w = 0; w < 4u; w++)
            for (t = 0; t < W[w].times; t++)
                for (i = 0; i < W[w].steps; i++, k++, tick += W[w].ticks)
                    if (k < hn) CHECK(near(hl[k].at, tick * q / 24u) && hl[k].pos == i && hl[k].slot == KIT0[W[w].kit].p[P_CUTOFF]);
        CHECK(k > 40u && hn > 36u);
        CHECK(set.slot == 3 && !set.edited); drain();
    }
    /* changes while it plays: kept when it goes on, back with them, SAVE writes them after STOP though another kit plays */
    ms(100); drain(); CHECK(ed_get(EC_CHNOW) == 1);
    set1(EC_P + P_CUTOFF, 71); CHECK(act(20, 6, 3) == 0 && ed_get(EC_SAVE) == 1);
    for (i = 0; i < 60 && set.slot != 47; i++) { ms(100); ask(4, 0, 0, 0); }
    CHECK(set.slot == 47 && set.kit.p[P_CUTOFF] == KIT0[47].p[P_CUTOFF]); drain(); CHECK(ed_get(EC_SAVE) == 1 && ed_get(EC_CHNOW) == 2);
    set1(EC_P + P_CUTOFF, 72);
    for (i = 0; i < 60 && set.slot != 3; i++) { ms(100); ask(4, 0, 0, 0); }
    CHECK(set.slot == 3 && set.kit.p[P_CUTOFF] == 71 && vp[P_CUTOFF] == 71 && set.edited && save_req);
    for (i = 0; i < 60 && set.slot != 47; i++) { ms(100); ask(4, 0, 0, 0); }
    CHECK(set.kit.p[P_CUTOFF] == 72 && set.edited && !save_req);
    clock_stop(); for (i = 0; i < 4; i++) { ms(1000); ask(4, 0, 0, 0); drain(); }
    CHECK(ed_get(EC_SAVE) == 0 && set.slot == 47);
    CHECK(act(21, 5, 3) == 0 && set.kit.p[P_CUTOFF] == 71 && !set.edited);
    /* PLAY starts at the first entry, from whatever kit; switched off, the kit stays */
    CHECK(act(22, 5, 20) == 0); clock_start(); play(2000); CHECK(set.slot == 3 && vp[P_CUTOFF] == 71);
    CHECK(set1(EC_CHON, 0)); play(clock_quarter() * 6u); CHECK(set.slot == 3);
    clock_stop(); ms(2500);
    set1(EC_CHAIN, 0); set1(EC_CHAIN, 0); set1(EC_CHAIN, 0); CHECK(!seq.n && !seq.on);

    /* the panel: SEQ again GROOVE, again CHAIN, back; the knobs; SEL */
    act(23, 7, 1); page = PG_VCF;
    press(BTN_SEQ); CHECK(page == PG_SEQ); press(BTN_SEQ); CHECK(page == PG_GROOVE);
    edit = 2; web_enc(ENC_KNOB1, 3); web_enc(ENC_KNOB1 + 1, -2); web_enc(ENC_KNOB1 + 2, 1); ms(12);
    CHECK(seq.ext.swing == 3 && seq.ext.st[2] == (2 | 1 << 3)); press(BTN_SEL); CHECK(seq.ext.st[3] == (2 | 1 << 3) && !seq.ext.st[2]);
    web_enc(ENC_KNOB1 + 3, -1); ms(12); CHECK(seq_count() == 6u);
    press(BTN_SEQ); CHECK(page == PG_CHAIN);
    web_enc(ENC_KNOB1 + 1, 1); ms(12); CHECK(seq.n == 1 && seq.e[0].kit == set.slot && seq.e[0].reps == 1);
    web_enc(ENC_KNOB1, 1); ms(12); web_enc(ENC_KNOB1 + 1, 1); ms(12); web_enc(ENC_KNOB1 + 1, 1); web_enc(ENC_KNOB1 + 2, 1); web_enc(ENC_KNOB1 + 3, 1); ms(12);
    CHECK(seq.n == 2 && seq.e[1].kit == set.slot + 1u && seq.e[1].reps == 2 && seq.on);
    press(BTN_SEL); CHECK(seq.n == 1); web_enc(ENC_KNOB1, -1); ms(12); press(BTN_SEL); CHECK(!seq.n);
    web_midi(0xB0, 118, 127); web_midi(0xB0, 119, 0); ms(30); CHECK(seq.ext.swing == SWING_MAX && !seq.on);
    press(BTN_SEQ); CHECK(page == PG_SEQ);
}

int main(void)
{
    uint32_t i, h;
    web_init();
    ms(50);

    /* HELLO, DUMP: the factory kit 1 as it is */
    CHECK(ask(0, 1, 0, 0) && rep[6] == 1 && rep[7] == 'D' && rep[8] == 'F' && rep[9] == 0 && rep[10] == EC_N);
    CHECK(!memcmp(rep + 11, "POCHWERK web", 11));
    dump();
    for (i = 0; i < NP; i++) CHECK(cell[EC_P + i] == KIT0[0].p[i]);
    CHECK(cell[EC_TEMPO] == 120 && cell[EC_BPM] == 120 && cell[EC_SLOT] == 0 && cell[EC_EDITED] == 0 && cell[EC_OCT] == 64 && cell[EC_SPK] == 1);

    /* SET: the voice hears it; it is not told back, the edited flag is; out of range is clamped and told */
    CHECK(set1(EC_P + P_CUTOFF, 99) && vp[P_CUTOFF] == 99);
    CHECK(cell[EC_P + P_CUTOFF] == KIT0[0].p[P_CUTOFF] && cell[EC_EDITED] == 1);
    CHECK(set1(EC_P + P_DIV, 77) && vp[P_DIV] == 5 && cell[EC_P + P_DIV] == 5);
    CHECK(set1(EC_PITCH + 2, 64 - 7) && vpitch[2] == -7 && set1(EC_PITCH + 2, 0) && vpitch[2] == -24 && cell[EC_PITCH + 2] == 40);
    CHECK(set1(EC_TEMPO, 200) && clk_tempo == 200 && cell[EC_BPM] == 200);
    CHECK(set1(EC_SLOT, 5) && set.slot == 0 && cell[EC_SLOT] == 0);
    {
        uint8_t d[9] = {EC_CAB + 21, 1 + S_VEL, 0, EC_CAB + 22, 1 + D_VCFMOD, 0, EC_CAB + 23, 64 - 20, 0};
        CHECK(ask(2, 4, d, 9) && !rep[6] && vcab_s[7] == 1 + S_VEL && vcab_d[7] == 1 + D_VCFMOD && vcab_a[7] == -20);
        d[3] = EC_N;                            /* a cell that is not there: nothing of it is set */
        d[1] = 1;
        CHECK(ask(2, 5, d, 9) && rep[6] == 1 && vcab_s[7] == 1 + S_VEL);
        CHECK(ask(2, 6, d, 8) && rep[6] == 1);
        CHECK(ask(2, 6, d, 0) && rep[6] == 1);
    }

    /* the panel: a knob turned on the FM-1 arrives */
    web_button(BTN_ENV, 1); web_button(BTN_ENV, 0); ms(5);
    web_enc(ENC_KNOB1 + 1, -1); ms(30); drain();
    CHECK(cell[EC_P + P_RESO] == KIT0[0].p[P_RESO] - 1u);

    /* the transport, the step playing; actions act once for a repeated seq */
    CHECK(act(10, 1, 1) == 0); ms(300); drain();
    CHECK(cell[EC_RUN] == 1);
    h = pushes; ms(1000); drain(); CHECK(pushes > h + 1u);   /* (200 BPM, quarters) */
    web_audio[0] = 38; web_audio[1] = 300; web_audio[2] = 16385;   /* ALIVE brings how the audio does: load, gaps USB, DAC */
    CHECK(ask(4, 1, 0, 0) == 13u && rep[6] == 38 && !rep[7] && rep[8] == (300 & 127) && rep[9] == 300 >> 7 && rep[10] == 1 && !rep[11]);
    web_audio[0] = web_audio[1] = web_audio[2] = 0;
    CHECK(act(11, 6, 2) == 0 && cell[EC_SAVE] == 1 && cell[EC_SLOT] == 2);   /* save as kit 3: waits for STOP */
    CHECK(act(12, 5, 4) == 1);                  /* another kit meanwhile: refused */
    CHECK(act(13, 1, 0) == 0);
    for (i = 0; i < 6; i++) { ask(4, i, 0, 0); ms(1000); drain(); }
    CHECK(cell[EC_RUN] == 0 && cell[EC_SAVE] == 0 && cell[EC_EDITED] == 0);
    h = seq_hits;
    act(14, 2, 0); act(14, 2, 0);
    CHECK(seq_hits == h + 1u && seq_pos == 0u);
    act(15, 3, 0); CHECK(seq_hits == h + 2u && seq_pos == 1u);

    /* kits: another, back to the saved one, a factory kit */
    CHECK(act(16, 5, 3) == 0 && cell[EC_SLOT] == 3 && cell[EC_P] == KIT0[3].p[0] && !cell[EC_EDITED]);
    CHECK(act(17, 5, 2) == 0 && set.kit.p[P_CUTOFF] == 99 && set.kit.cab[7].amt == -20);
    CHECK(act(18, 7, 6) == 0 && !memcmp(&set.kit, &KIT0[6], sizeof set.kit) && cell[EC_SLOT] == 2 && cell[EC_EDITED] == 1);
    CHECK(act(19, 42, 0) == 1 && act(20, 7, NKIT) == 1 && act(21, 5, NKIT) == 1);
    CHECK(act(22, 9, 19) == 0 && !memcmp(set.kit.pitch, KIT0[19].pitch, 8) && set.kit.p[P_CUTOFF] == KIT0[6].p[P_CUTOFF]);   /* its pattern */
    CHECK(act(23, 8, 8) == 0 && !memcmp(set.kit.pitch, KIT0[19].pitch, 8) && set.kit.p[P_CUTOFF] == KIT0[8].p[P_CUTOFF] &&    /* a sound */
          set.kit.p[P_LEN] == KIT0[19].p[P_LEN] && !memcmp(set.kit.cab, KIT0[8].cab, sizeof set.kit.cab));

    /* every factory kit is in range, and makes a sound */
    for (i = 0; i < NKIT; i++) {
        kit_t was = KIT0[i];
        uint32_t t, loud = 0;
        kit_check(&was);
        CHECK(!memcmp(&was, &KIT0[i], sizeof was) && text_w(&FONT_M, KIT_NAME[i]) <= 240);
        act(1, 5, i); act(2, 1, 1);
        for (t = 0; t < 800; t++) { web_render(45); if (web_out_buf[0] > 0.03f || web_out_buf[0] < -0.03f) loud++; }
        CHECK(loud > 5u);
        act(3, 1, 0); ms(1500);
    }

    /* the banks: a kit saved before 0.3 (alone in its blob) is still there after its neighbour 8 further on is saved */
    {
        kit_t old = KIT0[1];
        old.p[P_CUTOFF] = 42;
        blob_save(5, &old, sizeof old);
        CHECK(act(1, 5, 5) == 0 && set.kit.p[P_CUTOFF] == 42);
        CHECK(act(2, 5, 13) == 0 && set.kit.p[P_CUTOFF] == KIT0[13].p[P_CUTOFF]);
        set1(EC_P + P_CUTOFF, 43);
        CHECK(act(3, 6, 13) == 0); ms(1500); ask(4, 1, 0, 0); CHECK(cell[EC_SAVE] == 0);
        CHECK(act(4, 5, 5) == 0 && set.kit.p[P_CUTOFF] == 42);
        CHECK(act(5, 5, 21) == 0 && !memcmp(&set.kit, &KIT0[21], sizeof set.kit));
        CHECK(act(6, 5, 13) == 0 && set.kit.p[P_CUTOFF] == 43);
        /* and the 24-kit test builds' blobs, 3 kits each: read, and whole after the slot 40 further on is saved */
        kit_t old3[3] = {KIT0[4], {0}, KIT0[20]};
        old3[0].p[P_CUTOFF] = 44; old3[2].p[P_CUTOFF] = 45;
        blob_save(4, old3, sizeof old3);
        CHECK(act(7, 5, 4) == 0 && set.kit.p[P_CUTOFF] == 44 && act(8, 5, 20) == 0 && set.kit.p[P_CUTOFF] == 45);
        CHECK(act(9, 5, 12) == 0 && !memcmp(&set.kit, &KIT0[12], sizeof set.kit) && act(10, 5, 60) == 0 && !memcmp(&set.kit, &KIT0[60], sizeof set.kit));
        set1(EC_P + P_CUTOFF, 46);
        CHECK(act(11, 6, 60) == 0); ms(1500); ask(4, 1, 0, 0); CHECK(cell[EC_SAVE] == 0);
        CHECK(act(12, 5, 4) == 0 && set.kit.p[P_CUTOFF] == 44 && act(13, 5, 20) == 0 && set.kit.p[P_CUTOFF] == 45 &&
              act(14, 5, 60) == 0 && set.kit.p[P_CUTOFF] == 46);
    }

    /* the speaker off: only the DAC's gain (platform.c), the rendered sound goes on; kept with the settings */
    CHECK(set1(EC_SPK, 0) && out_off && (set.flags & F_SPK_OFF) && set1(EC_SPK, 1) && !out_off);

    /* MIDI CCs */
    dump();
    web_midi(0xB0, 74, 11); web_midi(0xB0, 14, 127); web_midi(0xB0, 31, 5); web_midi(0xB0, 85, 64);
    web_midi(0xB0, 90, 127); web_midi(0xB0, 104, 64 + 12); web_midi(0xB0, 117, 33); web_midi(0xB0, 86, 0);
    ms(30); drain();
    CHECK(cell[P_CUTOFF] == 11 && cell[0] == 127 && cell[17] == 5 && cell[18] == 1 && cell[23] == 8 && cell[EC_PITCH + 2] == 76 &&
          cell[EC_VEL + 7] == 33 && cell[19] == 0);
    web_midi(0xB0, 90, 0); ms(30); drain(); CHECK(cell[P_LEN] == 1);

    /* the effects: off in a factory kit, kept in the cables' spare bytes, told, saved; a kit of 0.4 has none */
    web_midi(0xB0, 94, 100); web_midi(0xB0, 75, 127); web_midi(0xB0, 78, 0); web_midi(0xB0, 93, 90); ms(30); drain();
    CHECK(cell[EC_FX + X_DMIX] == 100 && cell[EC_FX + X_TIME] == 7 && cell[EC_FX + X_PING] == 0 && cell[EC_FX + X_CMIX] == 90 && vfx[X_DMIX] == 100);
    CHECK(set1(EC_FX + X_TIME, 99) && cell[EC_FX + X_TIME] == 7 && set1(EC_FX + X_FB, 127) && set1(EC_TEMPO, 120));
    for (i = 0; i < NFX; i++) {                 /* the settings share bytes: each keeps to its own bits, over its whole range */
        kit_t k = KIT0[3];
        uint32_t v, q;
        for (q = 0; q < NFX; q++) CHECK(fx_get(&k, q) == FX_DEF[q]);
        for (q = 0; q < NFX; q++) fx_put(&k, q, (int32_t)(FX_HI[q] - q % 2u));
        for (v = 0; v <= FX_HI[i]; v++) {
            fx_put(&k, i, (int32_t)v);
            for (q = 0; q < NFX; q++) CHECK(fx_get(&k, q) == (q == i ? v : FX_HI[q] - q % 2u));
        }
        for (q = 0; q < NCAB; q++) CHECK(k.cab[q].src == KIT0[3].cab[q].src && k.cab[q].amt == KIT0[3].cab[q].amt);
    }
    web_midi(0xB0, 91, 50); web_midi(0xB0, 12, 9); web_midi(0xB0, 13, 8); ms(30); drain();
    CHECK(vfx[X_RMIX] == 50 && cell[EC_FX + X_SIZE] == 9 && cell[EC_FX + X_DAMP] == 8 && cell[EC_FX + X_TIME] == 7);
    CHECK(sizeof(kit_t) == 74u);                /* (0.3 and 0.4 read it, and we theirs) */
    CHECK(act(40, 5, 2) == 0 && vfx[X_DMIX] == 0 && vfx[X_CMIX] == 0 && vfx[X_TIME] == FX_DEF[X_TIME]);
    CHECK(act(41, 5, 8) == 0); set1(EC_FX + X_DMIX, 100); set1(EC_FX + X_FB, 127); set1(EC_FX + X_RMIX, 60); set1(EC_FX + X_SIZE, 127);
    act(42, 2, 0); ms(1500);                    /* one hit: the voice is over, its echoes are not */
    CHECK(!env_vca && snd_on);
    for (i = h = 0; i < 1000; i++) { web_render(45); if (web_out_buf[0] > 0.05f || web_out_buf[1] > 0.05f) h++; }
    CHECK(h > 5u);
    CHECK(act(43, 6, 8) == 0); ms(100); ask(4, 2, 0, 0); drain();   /* SAVE hushes them, then writes */
    CHECK(cell[EC_SAVE] == 0 && !snd_on && !dl_n && !rv_n);
    CHECK(act(44, 5, 9) == 0 && vfx[X_DMIX] == 0 && act(45, 5, 8) == 0 && vfx[X_DMIX] == 100 && vfx[X_FB] == 127 && vfx[X_RMIX] == 60 && vfx[X_SIZE] == 127);
    set1(EC_FX + X_FB, 40); set1(EC_FX + X_SIZE, 60); act(46, 2, 0);
    for (i = 0; i < 12 && snd_on; i++) { ms(1000); ask(4, 3, 0, 0); drain(); }
    CHECK(i > 1u && !snd_on);                   /* and they end by themselves */
    {   /* cables to the effects: VELO opens the reverb though its MIX is 0, the same step at VELOCITY 0 closes it; in silence too */
        static const uint8_t CB[3] = {1 + S_VEL, 1 + D_XRMIX, 64 + 63};
        CHECK(act(47, 5, 10) == 0); set1(EC_VEL, 127); set1(EC_VEL + 1, 0);
        act(48, 2, 0); ms(300); CHECK(!rv_n && !fx_on);
        for (i = 0; i < 3u; i++) set1(EC_CAB + 21 + i, CB[i]);
        act(49, 2, 0); ms(300); CHECK(rv_n && fx_on == 1u << X_RMIX && fx_set(X_RMIX) > 115 && vfx[X_RMIX] == 0);
        set1(EC_CAB + 21, 1 + S_VCAEG); ms(2500); CHECK(!env_vca && fx_set(X_RMIX) == 0);
        set1(EC_CAB + 22, 1 + D_XDEPTH); set1(EC_CAB + 23, 0); set1(EC_CAB + 21, 1 + S_VCFEG);   /* minus: it dips, and comes back */
        act(50, 2, 0); ms(20); CHECK(fx_set(X_DEPTH) < 64); ms(8000); CHECK(fx_set(X_DEPTH) == 64 && !snd_on);
        CHECK(act(51, 6, 10) == 0); ms(100); CHECK(act(52, 5, 11) == 0 && act(53, 5, 10) == 0 && set.kit.cab[7].dst == 1 + D_XDEPTH);
        CHECK(act(54, 5, 8) == 0);
        set1(EC_FX + X_SIZE, 60); set1(EC_FX + X_DMIX, 100);
    }
    web_button(BTN_FX, 1); web_button(BTN_FX, 0); ms(12); CHECK(page == PG_MIX);
    web_button(BTN_FX, 1); web_button(BTN_FX, 0); ms(12); CHECK(page == PG_DELAY);
    web_enc(ENC_KNOB1, -1); web_button(BTN_SEL, 1); web_button(BTN_SEL, 0); ms(12); CHECK(vfx[X_TIME] == 5 && vfx[X_PING] == 0);
    web_button(BTN_FX, 1); web_button(BTN_FX, 0); ms(12); CHECK(page == PG_CHORUS);
    web_enc(ENC_KNOB1 + 3, 5); web_enc(ENC_KNOB1 + 2, 1); ms(12); CHECK(vfx[X_CMIX] == 1 && vfx[X_PING] == 0);
    web_button(BTN_FX, 1); web_button(BTN_FX, 0); ms(12); CHECK(page == PG_REVERB);
    web_enc(ENC_KNOB1, -1); ms(12); CHECK(vfx[X_SIZE] == 59);
    web_button(BTN_FX, 1); web_button(BTN_FX, 0); ms(12); CHECK(page == PG_DRIVE);
    web_enc(ENC_KNOB1, 1); web_enc(ENC_KNOB1 + 1, 1); ms(12); CHECK(vfx[X_DRIVE] == 1);
    web_midi(0xB0, 92, 127); ms(12); CHECK(vfx[X_DRIVE] == 31 && vfx[X_CMIX] == 1 && vfx[X_RMIX] == 60);
    web_button(BTN_FX, 1); web_button(BTN_FX, 0); ms(12); CHECK(page == PG_MIX);
    dump();

    {   /* the morph: from kit 11 to kit 4 and back, exactly; a change on the way is the new start */
        kit_t a, z;
        CHECK(act(60, 5, 10) == 0); a = set.kit; z = KIT0[3];
        CHECK(set1(EC_MTO, 3) && mo_to == 3 && !memcmp(&a, &set.kit, sizeof a) && !set.edited);
        set1(EC_MPOS, 63); CHECK(mo_pos == 63 && set.edited && memcmp(&a, &set.kit, sizeof a));
        CHECK(set.kit.p[P_CUTOFF] == mo_mix(a.p[P_CUTOFF], z.p[P_CUTOFF], 63) && set.kit.p[P_VCO1_WAVE] == a.p[P_VCO1_WAVE]);
        for (i = 0; i < 128; i++) { kit_t c; morph(3, i); c = set.kit; kit_check(&c); CHECK(!memcmp(&c, &set.kit, sizeof c)); }
        kit_check(&z); CHECK(!memcmp(&z, &set.kit, sizeof z));
        web_midi(0xB0, 9, 0); ms(30); CHECK(mo_pos == 0 && !memcmp(&a, &set.kit, sizeof a));
        set1(EC_MPOS, 90); set1(EC_P + P_CUTOFF, 5); CHECK(mo_pos == 0 && set.kit.p[P_CUTOFF] == 5); a = set.kit;
        web_button(BTN_HOME, 1); web_button(BTN_HOME, 0); ms(12); CHECK(page == PG_PATCH);
        web_button(BTN_HOME, 1); web_button(BTN_HOME, 0); ms(12); CHECK(page == PG_MORPH);
        web_enc(ENC_KNOB1 + 1, 1); ms(12); CHECK(mo_pos == 1);
        web_enc(ENC_KNOB1 + 1, -1); ms(12); CHECK(mo_pos == 0 && !memcmp(&a, &set.kit, sizeof a));
        CHECK(act(61, 5, 10) == 0);
    }
    {   /* the oscilloscope: nothing yet, then 160 points; loud after a hit */
        uint8_t dv = 4; uint32_t lo = 127, hi = 0, m;
        act(62, 2, 0);
        CHECK(ask(6, 20, &dv, 1) == 7); act(63, 2, 0);
        m = ask(6, 21, &dv, 1); CHECK(m == 7u + SC_N);
        for (i = 0; i < SC_N; i++) { if (rep[6 + i] < lo) lo = rep[6 + i]; if (rep[6 + i] > hi) hi = rep[6 + i]; }
        CHECK(hi > 64u && lo < 64u);
    }
    sequencer();
    {   /* the morph takes the steps' extras along, half way; a change to them is a new start */
        act(70, 5, 1); set1(EC_SWING, 5); set1(EC_MTO, 30);
        set1(EC_MPOS, 63); CHECK(seq.ext.swing == 5); set1(EC_MPOS, 64); CHECK(!seq.ext.swing); set1(EC_MPOS, 20); CHECK(seq.ext.swing == 5 && mo_pos == 20);
        set1(EC_ST, 3); CHECK(!mo_pos); set1(EC_MPOS, 20); CHECK(seq.ext.st[0] == 3);
    }
    ms(500); dump();

    /* what the page holds is what the FM-1 has; no message was lost */
    for (i = 0; i < EC_N; i++) CHECK(i == EC_STEP || cell[i] == ed_get(i));
    CHECK(!push_gap);

    /* not asked any more: silence, also when the panel is used; a strange frame gets no answer */
    ms(3500); drain();
    h = pushes; web_enc(ENC_KNOB1, 3); ms(100); drain();
    CHECK(pushes == h);
    { uint8_t *b = web_sx_buf(); b[0] = 0xF0; b[1] = 0x7D; b[2] = 'X'; b[3] = 'D'; b[4] = 0; b[5] = 1; b[6] = 0xF7; web_sx_in(7); }
    rep_n = 0; ms(20); drain(); CHECK(!rep_n && !sx_frame_len);

    printf(fails ? "%d FAILED\n" : "editor protocol and MIDI CCs: ok\n", fails);
    return fails != 0;
}
