/* SPDX-License-Identifier: GPL-3.0-only */
/* The chain in the main loop (pochwerk_seq.h plays it), and what writes a rhythm: Euclid, rotation.
 *
 * PLAY starts the chain at its first entry. The next entry's kit is read as soon as one starts, so its first step waits for
 * nothing. Changes to a kit while the chain runs stay: it is put aside (stash) when the chain goes on, comes back with them,
 * and SAVE writes it once stopped, whichever kit plays by then. */
#pragma once

static uint32_t save_req, save_fail;
static uint32_t ch_gen;                         /* counts what makes the kit made ready an old one */
static uint8_t eu_rot, eu_vel[8];               /* EUCLID: turned by so many steps; the velocities of steps it silenced */
typedef struct { uint8_t slot, want; kit_t kit; kext_t ext; } stash_t;   /* slot: 1 + the kit, 0 = free; want: SAVE was pressed */
static stash_t stash[NCHAIN];

static void chain_changed(void) { ch_gen++; }
static void kit_new(void) { eu_rot = 0; memset(eu_vel, 0, sizeof eu_vel); }
static stash_t *stash_find(uint32_t slot1)
{
    uint32_t i;
    for (i = 0; i < NCHAIN; i++) if (stash[i].slot == slot1) return &stash[i];
    return 0;
}
static uint32_t stash_want(void)
{
    uint32_t i;
    for (i = 0; i < NCHAIN; i++) if (stash[i].slot && stash[i].want) return 1;
    return 0;
}
static void stash_drop(uint32_t slot) { stash_t *s = stash_find(slot + 1u); if (s) { s->slot = 0; chain_changed(); } }
static void stash_save(void)                    /* one of those SAVE was pressed for (stopped and silent) */
{
    uint32_t i;
    for (i = 0; i < NCHAIN; i++)
        if (stash[i].slot && stash[i].want) {
            save_fail = kit_save(stash[i].slot - 1u, &stash[i].kit, &stash[i].ext) != 0;
            stash[i].want = 0;
            if (!save_fail) stash[i].slot = 0;
            chain_changed();
            return;
        }
}
static void kit_leave(void)                     /* another kit comes: this one aside, if it has changes to keep */
{
    stash_t *s;
    uint32_t i;
    if (!save_req && !(set.edited && seq.on && clk_run)) return;
    s = stash_find(set.slot + 1u);
    if (!s) s = stash_find(0);
    for (i = 0; !s && i < NCHAIN; i++) if (!stash[i].want) s = &stash[i];
    if (!s) return;                             /* (9 kits waiting to be saved: the 9th is lost) */
    s->slot = (uint8_t)(set.slot + 1u); s->want = save_req != 0u;
    s->kit = set.kit; s->ext = seq.ext;
    save_req = 0;
    chain_changed();
}
static void kit_get(uint32_t slot, kit_t *k, kext_t *x, uint32_t *edited, uint32_t *want)   /* with the changes put aside */
{
    const stash_t *s = stash_find(slot + 1u);
    if (s) { *k = s->kit; *x = s->ext; *edited = 1; *want = s->want; }
    else { kit_read(slot, k, x); *edited = *want = 0; }
}
static void kit_enter(uint32_t slot)
{
    uint32_t ed, want;
    kit_get(slot, &set.kit, &seq.ext, &ed, &want);
    stash_drop(slot);
    set.slot = (uint8_t)slot;
    set.edited = (uint8_t)ed;
    save_req = want;
    nx_ready = 0;                               /* (made for the kit before) */
    kit_new();
}

/* ---- the list */
static uint32_t chain_now(void) { return seq.on && clk_run && ch_ent < seq.n ? ch_ent + 1u : 0u; }
static void chain_on(uint32_t on)
{
    seq.on = on != 0u;
    if (!seq.on) ch_ent = CH_NONE;
}
static void chain_set(uint32_t i, uint32_t kit1, uint32_t reps)   /* kit1: 1 + the kit, 0 = take the entry out */
{
    if (kit1 > NKIT) return;
    if (!kit1) {
        if (i >= seq.n) return;
        fm1_irq_off();
        if (ch_ent != CH_NONE && ch_ent >= i) ch_ent = ch_ent ? ch_ent - 1u : CH_NONE;
        nx_ready = 0;
        fm1_irq_on();
        for (; i + 1u < seq.n; i++) seq.e[i] = seq.e[i + 1u];
        seq.n--;
    } else {
        if (i >= seq.n) { if (seq.n >= NCHAIN) return; i = seq.n++; }
        seq.e[i].kit = (uint8_t)(kit1 - 1u);
        seq.e[i].reps = (uint8_t)clampi((int32_t)reps, 1, REPS_MAX);
    }
    chain_changed();
}
static void chain_check(void)
{
    uint32_t i;
    seq.on &= 1u;
    if (seq.n > NCHAIN) seq.n = 0;
    for (i = 0; i < seq.n; i++) { seq.e[i].kit %= NKIT; seq.e[i].reps = (uint8_t)clampi(seq.e[i].reps, 1, REPS_MAX); }
}

static void chain_take(void)                    /* the ISR went on to the next entry: the panel follows */
{
    if (!ch_taken) return;
    if (!nx_same) {
        kit_leave();
        set.kit = nx_kit; seq.ext = nx_ext;
        set.slot = (uint8_t)nx_slot; set.edited = (uint8_t)nx_edited; save_req = nx_want;
        stash_drop(nx_slot);
        kit_new();
        dirty = 1; t_change = fm1_ms;
    }
    ch_taken = 0;
}
static void chain_poll(void)                    /* each pass: the next kit ready in time */
{
    uint32_t e, slot, same;
    chain_take();
    ch_go = seq.on && seq.n;
    if (!ch_go) { nx_ready = 0; return; }
    if (ch_ent < seq.n) ch_reps = seq.e[ch_ent].reps;
    else if (ch_ent != CH_NONE) ch_ent = CH_NONE;
    else ch_reps = 1;                           /* (switched on while playing: from the next time round) */
    e = clk_run && ch_ent != CH_NONE ? (ch_ent + 1u) % seq.n : 0u;
    slot = seq.e[e].kit; same = slot == set.slot;
    if (nx_ready && nx_ent == e && nx_slot == slot && nx_same == same && nx_reps == seq.e[e].reps && nx_gen == ch_gen) return;
    fm1_irq_off();
    nx_ready = 0;                               /* (from here on the ISR keeps its hands off) */
    fm1_irq_on();
    if (ch_taken) return;                       /* (it was quicker: the next pass) */
    nx_ent = e; nx_slot = slot; nx_same = same; nx_reps = seq.e[e].reps; nx_gen = ch_gen;
    if (!same) kit_get(slot, &nx_kit, &nx_ext, &nx_edited, &nx_want);
    fm1_irq_off();                              /* (everything written before it says so) */
    nx_ready = 1;
    fm1_irq_on();
}

/* ---- the rhythm: velocities, chances and ratchets of the steps up to LENGTH */
static uint32_t seq_count(void)                 /* steps that play */
{
    uint32_t i, n = 0;
    for (i = 0; i < set.kit.p[P_LEN]; i++) n += set.kit.vel[i] != 0u;
    return n;
}
static void seq_euclid(uint32_t hits)           /* so many, as evenly as the steps allow; a step silenced keeps its velocity for later */
{
    uint32_t i, len = set.kit.p[P_LEN];
    if (hits > len) hits = len;
    for (i = 0; i < len; i++) {
        uint8_t *v = &set.kit.vel[i];
        uint32_t on = (i + len - eu_rot % len) % len * hits % len < hits;
        if (*v) eu_vel[i] = *v;
        *v = !on ? 0u : eu_vel[i] ? eu_vel[i] : 100u;
    }
}
static void seq_rotate(uint32_t later)          /* one step later (or earlier), round LENGTH; the pitches stay */
{
    uint32_t i, k, len = set.kit.p[P_LEN], by = later ? len - 1u : 1u;
    uint8_t v[8], s[8], m[8];
    for (i = 0; i < len; i++) { k = (i + by) % len; v[i] = set.kit.vel[k]; s[i] = seq.ext.st[k]; m[i] = eu_vel[k]; }
    for (i = 0; i < len; i++) { set.kit.vel[i] = v[i]; seq.ext.st[i] = s[i]; eu_vel[i] = m[i]; }
    eu_rot = (uint8_t)((eu_rot + (later ? 1u : len - 1u)) % len);
}
