/* SPDX-License-Identifier: GPL-3.0-only */
/* The sequencer in the audio ISR: the clock's ticks become steps, a step becomes hits.
 *
 *   SWING    every second step of the clock's grid comes later: at 50 + swing % of the pair (66: triplets, 75: dotted)
 *   CHANCE   a step plays 8 - n times in 8, by the dice (not when it is played by hand)
 *   RATCHET  1 + n hits, evenly over the time the step has, also when it is played by hand
 *   the chain: when the pattern has played REPEATS times, the next kit starts on the very frame its first step is due. The
 *   main loop has it ready long before (nx_*, pochwerk_chain.h); the ISR takes it (ch_taken) and the main loop follows
 *
 * With none of them it is the plain 8-step sequencer, to the frame. */
#pragma once

/* the main loop writes, the ISR takes (nx_ready last, with the ISR held off) */
static volatile uint32_t ch_go, nx_ready, ch_taken;   /* the chain plays; the next kit is ready; the ISR took it */
static uint32_t nx_same, nx_ent, nx_reps, nx_slot, nx_edited, nx_want, nx_gen;   /* same: the kit that plays already */
static kit_t nx_kit;
static kext_t nx_ext;
#define CH_NONE 255u
static volatile uint32_t ch_ent = CH_NONE, ch_reps = 1;   /* the entry that plays, how often */
static void voice_set(const kit_t *kit, const kext_t *x);

/* the ISR's own */
static uint32_t clk_q;                          /* (kit_clock.h: this quarter, frames; the transport runs) */
static volatile uint32_t clk_run;
static uint32_t clock_quarter(void);
static uint32_t seq_now;                        /* this block's first frame */
static uint32_t ev_at[4], ev_len[4], ev_r, ev_w;   /* the steps due: when, how long */
static uint8_t ev_kind[4];
enum { EV_TOP = 1, EV_SWAP = 2 };               /* the first step after START; the first of the chain's next kit */
static uint32_t seq_base, seq_loops, seq_rnd = 0x2545F491u;   /* the tick this pattern counts from; how often it is through */
static uint32_t rat_at, rat_gap, rat_step, rat_vel;

static uint32_t step_ticks(void) { return DIV_TICKS[vp[P_DIV] % 6u]; }
static uint32_t step_frames(void) { return clock_quarter() * step_ticks() / 24u; }
static uint32_t seq_len(void) { uint32_t len = vp[P_LEN]; return len < 1u || len > 8u ? 8u : len; }

static void ratchet(uint32_t step, uint32_t vel, uint32_t at, uint32_t len)   /* after hit(): the rest of its hits */
{
    uint32_t n = ST_RT(vst[step & 7u]);
    if (!n || !vel) return;
    rat_gap = len / (n + 1u);
    rat_at = at + rat_gap;
    rat_step = step; rat_vel = vel;
    rat_n = n;
}

static void step_on(uint32_t kind, uint32_t at, uint32_t len)   /* the sequence moves one step and plays it */
{
    uint32_t pos, c;
    if (kind & EV_SWAP && nx_ready) {
        if (!nx_same) voice_set(&nx_kit, &nx_ext);
        ch_ent = nx_ent; ch_reps = nx_reps;
        nx_ready = 0; ch_taken = 1;
        kind = EV_TOP;
    }
    if (kind & EV_TOP || first) pos = seq_loops = 0;
    else if ((pos = (seq_pos + 1u) % seq_len()) == 0u) seq_loops++;
    first = 0;
    seq_pos = pos;
    rat_n = 0;                                  /* (a rest too ends the ratchet before it) */
    c = ST_CH(vst[pos]);
    if (c) { seq_rnd ^= seq_rnd << 13; seq_rnd ^= seq_rnd >> 17; seq_rnd ^= seq_rnd << 5; }
    if (vvel[pos] && (!c || (seq_rnd >> 13 & 7u) >= c)) {
        hit(pos, vvel[pos], kbd_tr);
        ratchet(pos, vvel[pos], at, len);
    } else seq_hits++;
}

static void app_tick(uint32_t tick, uint32_t ofs)   /* 24 a quarter while the transport runs (kit_clock.h) */
{
    uint32_t d = step_ticks(), len = clk_q * d / 24u, late = len * vswing / 50u, kind = 0, i;
    if (tick == 0u) { seq_base = 0; ev_r = ev_w; kind = EV_TOP; }
    if ((tick - seq_base) % d || ev_w - ev_r >= 4u) return;
    if (ch_go && nx_ready && (tick == 0u ? nx_ent == 0u : !first && (seq_pos + 1u) % seq_len() == 0u && seq_loops + 1u >= ch_reps)) {
        kind |= EV_SWAP;                        /* (on the grid, however the pattern before it swung; the new one's own steps count */
        seq_base = tick;                        /*  from here) */
        if (!nx_same) { d = DIV_TICKS[nx_kit.p[P_DIV] % 6u]; len = clk_q * d / 24u; late = len * nx_ext.swing / 50u; }
    }
    i = ev_w % 4u;
    if ((tick - seq_base) / d & 1u) { ev_at[i] = seq_now + ofs + late; ev_len[i] = len - late; }
    else { ev_at[i] = seq_now + ofs; ev_len[i] = len + late; }
    ev_kind[i] = (uint8_t)kind;
    ev_w++;
}

static void seq_transport(void)                 /* each block, after the clock: STOP ends what is still to come */
{
    static uint32_t was;
    if (was && !clk_run) { ev_r = ev_w; rat_n = 0; }
    was = clk_run;
}

static void seq_due(uint32_t end)               /* what is due before frame `end` */
{
    while (ev_r != ev_w && (int32_t)(ev_at[ev_r % 4u] - end) < 0) {
        uint32_t i = ev_r++ % 4u;
        step_on(ev_kind[i], ev_at[i], ev_len[i]);
    }
    while (rat_n && (int32_t)(rat_at - end) < 0) {
        uint32_t n = rat_n - 1u;
        hit(rat_step, rat_vel, kbd_tr);
        rat_n = n;
        rat_at += rat_gap;
    }
}
