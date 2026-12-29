/* SPDX-License-Identifier: GPL-3.0-only */
/* What the editor page (web/editor.html) sees of the Pochwerk, as kit_edit.h's cells, and the MIDI CCs.
 *
 *   cells 0..23   the parameters, in the order of the P_ enum
 *         24..31  the steps' pitch + 64          32..39  their velocity
 *         40..63  the 8 cables: OUT jack, IN jack (1 + the jack, 0 = not plugged), amount + 64
 *         64..68  tempo (BPM), MIDI channel (0 OMNI), SYNC (1 INTERNAL), octave + 64, speaker and phones (1 on)
 *         69..75  to be read only: the kit's slot, edited, running, the step playing, a MIDI clock leads, the tempo as
 *                 it is now (BPM), SAVE (0 done, 1 waits for STOP and silence, 2 the last one failed)
 *         76, 77  the morph: the kit it goes to (0..63), how far (0..127; 0 again when the kit is changed otherwise)
 *         78..89  the effects (kit_fx.h): delay TIME (0..7), FEEDBACK, TONE, MIX (0 off), chorus RATE, DEPTH, MIX (0
 *                 off), delay PING PONG (1), reverb SIZE, DAMPING, MIX (0 off), DRIVE (dB, 0 off)
 *         then    (in this order, after the last effect) the 8 steps' CHANCE (0..7: plays 8 - n times in 8) + 8 x RATCHET
 *                 (0..3: 1 + n hits); SWING (0..25: 50..75 %); the chain on (1); the entry that plays (1.., 0 none; to be
 *                 read only); the chain's 8 entries: kit (1..64, 0 = none) + 128 x (REPEATS - 1). An entry set to 0 is
 *                 taken out, those behind it move up; one behind the end goes to the end
 *   actions       1 transport (0 stop, 1 start), 2 play step (0..7), 3 ADVANCE, 4 RESET, 5 load kit (0..63),
 *                 6 save as kit (0..63), and of the factory kit (0..63) into the working one: 7 all of it, 8 its sound,
 *                 9 its pattern (the steps, LENGTH, CLOCK DIV, their extras),
 *                 10 EUCLID (0..8 hits), 11 rotate the rhythm (0 later, 1 earlier)
 *
 *   MIDI CC       14..31 parameters 0..17, 85..90 parameters 18..23, 71 RESONANCE, 74 CUTOFF (a switch's positions
 *                 share 0..127 evenly); 102..109 the steps' pitch (64 = 0, a semitone each), 110..117 their velocity;
 *                 75..78 the delay's TIME, FEEDBACK, TONE, PING PONG, 94 its MIX; 79 the chorus's RATE, 95 DEPTH, 93 MIX;
 *                 12 the reverb's SIZE, 13 DAMPING, 91 its MIX; 92 DRIVE; 9 the morph; 118 SWING, 119 the chain on (64..) */
#pragma once

enum { EC_P = 0, EC_PITCH = NP, EC_VEL = EC_PITCH + 8, EC_CAB = EC_VEL + 8, EC_TEMPO = EC_CAB + 3 * NCAB, EC_CH, EC_SYNC,
       EC_OCT, EC_SPK, EC_SLOT, EC_EDITED, EC_RUN, EC_STEP, EC_EXT, EC_BPM, EC_SAVE, EC_MTO, EC_MPOS, EC_FX, EC_ST = EC_FX + NFX,
       EC_SWING = EC_ST + 8, EC_CHON, EC_CHNOW, EC_CHAIN, EC_N = EC_CHAIN + NCHAIN };

static void kit_touched(void) { set.edited = 1; dirty = 1; t_change = fm1_ms; }

static uint32_t ed_get(uint32_t i)
{
    if (i < EC_PITCH) return set.kit.p[i];
    if (i < EC_VEL) return (uint32_t)(set.kit.pitch[i - EC_PITCH] + 64);
    if (i < EC_CAB) return set.kit.vel[i - EC_VEL];
    if (i < EC_TEMPO) {
        const cable_t *c = &set.kit.cab[(i - EC_CAB) / 3u];
        uint32_t f = (i - EC_CAB) % 3u;
        return f == 0u ? c->src : f == 1u ? c->dst : (uint32_t)(c->amt + 64);
    }
    if (i >= EC_CHAIN) return i - EC_CHAIN < seq.n ? seq.e[i - EC_CHAIN].kit + 1u + (seq.e[i - EC_CHAIN].reps - 1u) * 128u : 0u;
    if (i >= EC_ST && i < EC_SWING) return seq.ext.st[i - EC_ST];
    if (i >= EC_FX && i < EC_ST) return fx_get(&set.kit, i - EC_FX);
    switch (i) {
    case EC_TEMPO: return set.tempo;
    case EC_CH: return set.ch;
    case EC_SYNC: return set.sync_int;
    case EC_OCT: return (uint32_t)((int8_t)set.oct + 64);
    case EC_SPK: return !(set.flags & F_SPK_OFF);
    case EC_SLOT: return set.slot;
    case EC_EDITED: return set.edited;
    case EC_RUN: return clk_run;
    case EC_STEP: return seq_pos % 8u;
    case EC_SWING: return seq.ext.swing;
    case EC_CHON: return seq.on;
    case EC_CHNOW: return chain_now();
    case EC_EXT: return (uint32_t)clk_ext();
    case EC_MTO: return mo_to;
    case EC_MPOS: return mo_pos;
    case EC_BPM: return (clock_bpm10() + 5u) / 10u;
    default: return save_req || stash_want() ? 1u : save_fail ? 2u : 0u;
    }
}

static void ed_set(uint32_t i, uint32_t v)
{
    if (ed_get(i) == v) return;
    if (i < EC_PITCH) set.kit.p[i] = (uint8_t)clampi((int32_t)v, PM[i].lo, PM[i].hi);
    else if (i < EC_VEL) set.kit.pitch[i - EC_PITCH] = (int8_t)clampi((int32_t)v - 64, -24, 24);
    else if (i < EC_CAB) set.kit.vel[i - EC_VEL] = (uint8_t)clampi((int32_t)v, 0, 127);
    else if (i < EC_TEMPO) {
        cable_t *c = &set.kit.cab[(i - EC_CAB) / 3u];
        uint32_t f = (i - EC_CAB) % 3u;
        if (f == 0u) c->src = (uint8_t)clampi((int32_t)v, 0, NSRC);
        else if (f == 1u) c->dst = (uint8_t)clampi((int32_t)v, 0, NDST);
        else c->amt = (int8_t)clampi((int32_t)v - 64, -64, 63);
    } else if (i >= EC_ST && i < EC_SWING) seq.ext.st[i - EC_ST] = v & 31u;
    else if (i == EC_SWING) seq.ext.swing = (uint8_t)clampi((int32_t)v, 0, SWING_MAX);
    else if (i >= EC_FX && i < EC_ST) fx_put(&set.kit, i - EC_FX, (int32_t)v);
    else {
        switch (i) {
        case EC_MTO: morph(v < NKIT ? v : NKIT - 1u, mo_pos); return;
        case EC_MPOS: morph(mo_to, v < 127u ? v : 127u); return;
        case EC_TEMPO: clk_tempo = set.tempo = (uint8_t)clampi((int32_t)v, 40, 240); break;
        case EC_CH: set.ch = (uint8_t)clampi((int32_t)v, 0, 16); break;
        case EC_SYNC: set.sync_int = v != 0u; clock_set_sync(set.sync_int); break;
        case EC_OCT: set.oct = (uint8_t)clampi((int32_t)v - 64, -2, 2); break;
        case EC_SPK: set.flags = (uint8_t)(v ? set.flags & ~F_SPK_OFF : set.flags | F_SPK_OFF); break;
        case EC_CHON: chain_on(v != 0u); break;
        default:
            if (i < EC_CHAIN) return;
            chain_set(i - EC_CHAIN, v & 127u, (v >> 7) + 1u);
        }
        dirty = 1; t_change = fm1_ms;
        return;
    }
    kit_touched();
    morph_check();
}

static uint32_t ed_act(uint32_t a, uint32_t arg)
{
    switch (a) {
    case 1: if (arg) clock_start(); else clock_stop(); return 0;
    case 2: publish(); push(T_STEP, arg & 7u, 127, 0); return 0;   /* (as the step's key: at the step's own velocity) */
    case 3: push(T_ADV, 0, 0, 0); return 0;
    case 4: push(T_RESET, 0, 0, 0); return 0;
    case 5:
        if (arg >= NKIT || save_req) return 1;     /* (a kit still waiting to be saved would be lost) */
        kit_load(arg); publish(); dirty = 1; t_change = fm1_ms; msg = KIT_NAME[arg]; msg_t = fm1_ms;
        return 0;
    case 6:
        if (arg >= NKIT || save_req) return 1;
        stash_drop(arg);
        set.slot = (uint8_t)arg;
        save_req = 1; save_fail = 0;
        msg = clk_run ? "SAVES WHEN STOPPED" : 0; msg_t = fm1_ms;
        return 0;
    case 7: case 8: case 9: {
        const kit_t was = set.kit;
        if (arg >= NKIT) return 1;
        set.kit = KIT0[arg];
        if (a != 7u) {                          /* one's sound with the other's pattern */
            const kit_t *pat = a == 9u ? &KIT0[arg] : &was;
            if (a == 9u) { set.kit = was; memset(&seq.ext, 0, sizeof seq.ext); }
            memcpy(set.kit.pitch, pat->pitch, sizeof set.kit.pitch);
            memcpy(set.kit.vel, pat->vel, sizeof set.kit.vel);
            set.kit.p[P_LEN] = pat->p[P_LEN]; set.kit.p[P_DIV] = pat->p[P_DIV];
        } else memset(&seq.ext, 0, sizeof seq.ext);
        kit_new();
        kit_touched(); publish();
        return 0;
    }
    case 10: if (arg > 8u) return 1; seq_euclid(arg); kit_touched(); return 0;
    case 11: seq_rotate(!arg); kit_touched(); return 0;
    default: return 1;
    }
}

static void cc_in(uint32_t n, uint32_t v)        /* a MIDI CC kit_midi.h does not take itself (main loop, or LCD_IDLE) */
{
    uint32_t i;
    if (n >= 14u && n <= 31u) i = n - 14u;
    else if (n >= 85u && n <= 90u) i = n - 85u + 18u;
    else if (n == 71u) i = P_RESO;
    else if (n == 74u) i = P_CUTOFF;
    else if (n >= 102u && n <= 109u) { ed_set(EC_PITCH + n - 102u, v); return; }
    else if (n >= 110u && n <= 117u) { ed_set(EC_VEL + n - 110u, v); return; }
    else if (n == 12u || n == 13u) { ed_set(EC_FX + X_SIZE + n - 12u, v); return; }
    else if (n == 118u) { ed_set(EC_SWING, v * (SWING_MAX + 1u) / 128u); return; }
    else if (n == 119u) { ed_set(EC_CHON, v >= 64u); return; }
    else if (n == 9u) { ed_set(EC_MPOS, v); return; }
    else if (n == 92u) { ed_set(EC_FX + X_DRIVE, v / 4u); return; }
    else if (n == 91u) { ed_set(EC_FX + X_RMIX, v); return; }
    else if ((n >= 75u && n <= 79u) || (n >= 93u && n <= 95u)) {
        static const uint8_t X75[5] = {X_TIME, X_FB, X_TONE, X_PING, X_RATE}, X93[3] = {X_CMIX, X_DMIX, X_DEPTH};
        i = n < 93u ? X75[n - 75u] : X93[n - 93u];
        ed_set(EC_FX + i, FX_HI[i] < 127u ? v * (FX_HI[i] + 1u) / 128u : v);
        return;
    }
    else return;
    if (PM[i].hi < 127u) v = PM[i].lo + v * (PM[i].hi - PM[i].lo + 1u) / 128u;
    ed_set(EC_P + i, v);
}

#define EDIT_CELLS ((uint32_t)EC_N)
#define EDIT_GET(i) ed_get(i)
#define EDIT_SET(i, v) ed_set(i, v)
#define EDIT_ACT(a, arg) ed_act(a, arg)
#define EDIT_SCOPE(d, div) scope_take(d, div)
#define EDIT_TAG0 'D'
#define EDIT_TAG1 'F'
#include "kit_edit.h"
