/* SPDX-License-Identifier: GPL-3.0-only */
/* Pochwerk: an analog-percussion voice in the manner of a "drummer from another mother", for the M-VAVE FM-1.
 * Unofficial: not affiliated with, endorsed by or connected to Moog Music or M-VAVE.
 *
 * The voice, as the original's signal flow has it:
 *   VCO 1, VCO 2      square or triangle; one decay envelope (VCO DECAY) sweeps both, each by its own bipolar
 *                     amount (VCO 1 EG, VCO 2 EG); VCO 1 frequency-modulates VCO 2 (1>2 FM); VCO 2 hard-syncs to
 *                     VCO 1 (HARD SYNC); the sequencer's pitch goes to VCO 1 & 2, to VCO 2 only, or nowhere (SEQ PMOD)
 *   MIXER             VCO 1, noise, VCO 2 levels: turned up they drive the filter into saturation, as the real one
 *   VCF               a 4-pole ladder, low pass or high pass, CUTOFF, RESONANCE (to self-oscillation), its own decay
 *                     envelope with a bipolar amount, and NOISE/VCF MOD (noise shaking the cutoff)
 *   VCA               a decay envelope with a FAST or SLOW attack, VOLUME
 *   SEQUENCER         8 steps, a PITCH and a VELOCITY each; the velocity sets how far all three envelopes open. A step
 *                     can play by CHANCE or as a RATCHET of 2..4; SWING; up to 8 kits play as a CHAIN (pochwerk_seq.h)
 *
 * The panel:
 *   EDIT  LFO  FX  ENV  ARP  SEQ   the pages VCO 1, VCO 2, MIXER, VCF, VCA, SEQ (ALGORITHM steps through them too)
 *   SEQ again                      GROOVE: SWING, CHANCE and RATCHET of the step, EUCLID (so many hits spread evenly; SEL
 *                                  rotates them); once more CHAIN: entry, its KIT, REPEAT, ON / OFF (SEL takes it out)
 *   KNOB 1..4                      the four controls of the page; SEL flips the page's switch (wave, LP/HP, attack)
 *   PLAY                           RUN / STOP (our tempo, or a MIDI clock's)       REC  ADVANCE (one step on, plays it)
 *   SELECT                         the step being edited                           PRESETS  the kit, 1..24
 *   SAVE                           the kit into its slot (stopped: now; running: when stopped)
 *   keys F3..F4, white             steps 1..8: picks the step to edit (stopped: plays it too)
 *   keys F#3 G#3 A#3               TRIGGER (the current step), ADVANCE, RESET (the next step is 1)
 *   keys C#4 D#4                   random pitches, random velocities (of the 8 steps)
 *   keys F#4..G5                   play the voice chromatically (C5 = no transpose); held while the sequence runs, they
 *                                  transpose it; OCT- OCT+ shift them
 *   GLO                            MIDI channel, SYNC, tempo, SPEAKER (off: USB audio plays on); REC = tap tempo
 *   MIDI in                        notes 36..43 play steps 1..8, other notes play chromatically around 60, with their
 *                                  velocity; pitch bend; CC 7; a MIDI clock runs the sequencer (SYNC AUTO);
 *                                  a CC for every control (pochwerk_edit.h)
 *   the editor                     web/editor.html, over USB: everything above on one page (pochwerk_edit.h, kit_edit.h)
 *
 * Built on Dinghy (zvenson), Felucca's platform (Leo Kuroshita, Hugelton Instruments) as SLOOP (isod89) carries it.
 * The chip's rules: integers only, no double, no 64-bit division (docs/RULES.md). */
#define APP_NAME "POCHWERK"
/* the name the computer shows, and a product id of its own (pid.codes' test range, 1209:0001..0010): Windows keeps the
 * name it first saw for an id, and the other FM-1 firmwares share 0001 (the FM-1 went on as "Patchwerk") */
#if BOARD_SMK37
#define FELUCCA_USB_NAME u"Pochwerk SMK-37"
#else
#define FELUCCA_USB_NAME u"Pochwerk FM-1"
#endif
#define FELUCCA_USB_PID 0x000A                 /* (000D was "DFAM FM-1", its name until Pochwerk) */
#include <stdint.h>
static void app_idle(void);
static void clock_rt(uint32_t st);
#define LCD_IDLE app_idle
#define MIDI_RT_HOOK(st) clock_rt(st)
#define LCD_MIRROR 1
#include "platform.c"
#include "pochwerk_tables.h"
#include "pochwerk_font.h"                          /* FONT_M (24 px), FONT_B (32 px), bold */

/* ================================================================ the parameters */
enum {
    P_VCO_DEC, P_VCO1_EG, P_VCO1_FREQ, P_FM,            /* page VCO 1 */
    P_PMOD, P_VCO2_EG, P_VCO2_FREQ, P_SYNC,             /* page VCO 2 */
    P_VCO1_LVL, P_NOISE_LVL, P_VCO2_LVL, P_NOISE_VCF,   /* page MIXER */
    P_CUTOFF, P_RESO, P_VCF_EG, P_VCF_DEC,              /* page VCF */
    P_VCA_DEC, P_VOLUME, P_VCA_ATK, P_DIV,              /* page VCA */
    P_VCO1_WAVE, P_VCO2_WAVE, P_VCF_MODE, P_LEN,        /* switches, the sequence's length */
    NP
};
enum { K_NUM, K_BIP, K_NOTE, K_TIME, K_SW };
static const char *const L_PMOD[] = {"VCO 1+2", "OFF", "VCO 2"};
static const char *const L_OFFON[] = {"OFF", "ON"};
static const char *const L_WAVE[] = {"SQUARE", "TRIANGLE"};
static const char *const L_MODE[] = {"LOW PASS", "HIGH PASS"};
static const char *const L_ATK[] = {"FAST", "SLOW"};
static const char *const L_DIV[] = {"1/32", "1/16T", "1/16", "1/8T", "1/8", "1/4"};
static const uint8_t DIV_TICKS[6] = {3, 4, 6, 8, 12, 24};   /* MIDI clocks (24 a quarter) a step */
static const struct { const char *name; uint8_t lo, hi, kind; const char *const *lab; } PM[NP] = {
    {"VCO DECAY", 0, 127, K_TIME, 0},   {"VCO 1 EG AMT", 0, 127, K_BIP, 0},
    {"VCO 1 FREQ", 0, 127, K_NOTE, 0},  {"1>2 FM AMT", 0, 127, K_NUM, 0},
    {"SEQ PITCH MOD", 0, 2, K_SW, L_PMOD}, {"VCO 2 EG AMT", 0, 127, K_BIP, 0},
    {"VCO 2 FREQ", 0, 127, K_NOTE, 0},  {"HARD SYNC", 0, 1, K_SW, L_OFFON},
    {"VCO 1 LEVEL", 0, 127, K_NUM, 0},  {"NOISE LEVEL", 0, 127, K_NUM, 0},
    {"VCO 2 LEVEL", 0, 127, K_NUM, 0},  {"NOISE/VCF MOD", 0, 127, K_NUM, 0},
    {"CUTOFF", 0, 127, K_NUM, 0},       {"RESONANCE", 0, 127, K_NUM, 0},
    {"VCF EG AMT", 0, 127, K_BIP, 0},   {"VCF DECAY", 0, 127, K_TIME, 0},
    {"VCA DECAY", 0, 127, K_TIME, 0},   {"VOLUME", 0, 127, K_NUM, 0},
    {"VCA ATTACK", 0, 1, K_SW, L_ATK},  {"CLOCK DIV", 0, 5, K_SW, L_DIV},
    {"VCO 1 WAVE", 0, 1, K_SW, L_WAVE}, {"VCO 2 WAVE", 0, 1, K_SW, L_WAVE},
    {"VCF MODE", 0, 1, K_SW, L_MODE},   {"LENGTH", 1, 8, K_NUM, 0},
};

/* the patchbay: up to 8 cables, each from an OUT jack to an IN jack through an attenuverter (-64..63). Cables to the
 * same IN add up (as a mult and a mixer would); the jacks are the original's, less the clock and audio ones */
enum { S_VCAEG, S_VCFEG, S_VCOEG, S_VCO1, S_VCO2, S_VEL, S_PITCH, S_NOISE, S_TRIG, NSRC };
enum { D_VCA, D_VEL, D_VCADEC, D_VCFDEC, D_NOISE, D_VCODEC, D_VCFMOD, D_VCO1, D_FM, D_VCO2,
       D_XFB, D_XTONE, D_XDMIX, D_XRATE, D_XDEPTH, D_XCMIX, D_XSIZE, D_XDAMP, D_XRMIX, D_XDRIVE, NDST };   /* D_XFB..: the effects' knobs */
#define D_VOICE ((uint32_t)D_XFB)               /* the IN jacks before it are the voice's */
static const char *const SRC_NAME[NSRC] = {"VCA EG", "VCF EG", "VCO EG", "VCO 1", "VCO 2", "VELO", "PITCH", "NOISE", "TRIG"};
static const char *const DST_NAME[NDST] = {"VCA CV", "VELO", "VCA DEC", "VCF DEC", "NOISE", "VCO DEC", "VCF MOD",
                                           "VCO1 CV", "FM AMT", "VCO2 CV", "DLY FB", "DLY TONE", "DLY MIX", "CHO RATE",
                                           "CHO DEPTH", "CHO MIX", "REV SIZE", "REV DAMP", "REV MIX", "DRIVE"};
#define NCAB 8u
typedef struct { uint8_t src, dst; int8_t amt; uint8_t fx; } cable_t;   /* src, dst: 1 + the jack, 0 = not plugged; fx: below */

/* a kit: the sound, the 8 steps and the cables (what a preset slot keeps). The effects' 8 settings (kit_fx.h) live in the
 * spare bits of the cables and of the kit's head (fx_get, fx_put), each XOR its default: every kit saved before 0.5, and every factory kit, has 0 there = no effect,
 * and 0.4 still reads a kit saved now (it plays it dry) */
#define KIT_VER 2u
typedef struct { uint8_t ver, pad; uint8_t p[NP]; int8_t pitch[8]; uint8_t vel[8]; cable_t cab[NCAB]; } kit_t;
/* what the steps have beyond that: kept apart from the kit (blob_tail_save), so that an older firmware still reads the kit.
 * All 0: plain steps, as every kit saved before has them */
#define EXT_VER 1u
#define SWING_MAX 25u
typedef struct { uint8_t ver, swing; uint8_t st[8]; uint8_t spare[6]; } kext_t;   /* swing: the off-beat at 50 + swing % of a pair */
#define ST_CH(b) ((uint32_t)(b) & 7u)           /* a step's CHANCE: plays 8 - n times in 8 */
#define ST_RT(b) ((uint32_t)(b) >> 3 & 3u)      /* its RATCHET: 1 + n hits in the step's time */
#define CAB(s, d, a) {1 + (s), 1 + (d), (a), 0}
#define B(x) (64 + (x))                         /* a bipolar knob */
#define NKIT 64u
static const char *const KIT_NAME[NKIT] = {"INIT KICK", "TECHNO TOM", "ACID LINE", "METAL FM",
                                           "NOISE SNARE", "BLIPS", "WOOD PING", "SUB DRONE",
                                           "DEEP KICK", "PUNCH KICK", "SNARE", "CLOSED HAT",
                                           "OPEN HAT", "COWBELL", "RIM CLAVE", "CONGA",
                                           "TOM ROLL", "ACID BASS", "RUBBER BASS", "MINOR ARP",
                                           "DUB STAB", "FM BELL", "LASER ZAP", "INDUSTRIAL",
                                           "ROUND KICK", "CLICK KICK", "DIRTY KICK", "KICK N SNARE",
                                           "BREAKBEAT", "NOISE CLAP", "SHAKER", "RIDE",
                                           "TALKING DRUM", "CRAZY TOMS", "TABLA", "WOODBLOCK",
                                           "ZAP TOM", "TIN CAN", "BONGO RUN", "HAT MACHINE",
                                           "SEQ BASS", "OCTAVE BASS", "SYNC BASS", "GROWL BASS",
                                           "FM BASS", "DUB SUB", "SQUELCH", "TRIPLET BASS",
                                           "MUSIC BOX", "KALIMBA", "PENTA PLUCK", "FIFTHS",
                                           "CHIP ARP", "GLASS", "WHISTLE", "SYNC LEAD",
                                           "CUTOFF FM", "GHOST FILTER", "WATER DROPS", "ROBOT TALK",
                                           "WIND", "RADIO", "SLOW PULSE", "CHAOS"};
static const kit_t KIT0[NKIT] = {
    /* VCO1: dec eg1 f1 fm | VCO2: pmod eg2 f2 sync | MIX: l1 ln l2 nvcf | VCF: cut res eg dec | VCA: dec vol atk div |
     * wave1 wave2 mode len */
    {KIT_VER, 0, {38, B(36), 28, 0,   0, B(30), 35, 0,   110, 0, 40, 0,     70, 20, B(20), 40,  52, 110, 0, 2,  1, 0, 0, 8},
     {0, 0, 0, 0, 0, 0, 0, 0}, {127, 0, 70, 0, 127, 0, 70, 30},
     {{0}}},
    {KIT_VER, 0, {30, B(24), 40, 12,  0, B(18), 47, 0,   100, 6, 70, 10,    64, 52, B(26), 34,  40, 110, 0, 2,  1, 0, 0, 8},
     {0, 12, 7, 0, -5, 12, 3, 0}, {127, 50, 90, 0, 110, 70, 100, 40},
     {CAB(S_VCFEG, D_VCO2, 20), CAB(S_VEL, D_VCFMOD, 24)}},
    {KIT_VER, 0, {20, B(4), 33, 0,    0, B(4), 45, 0,    120, 0, 60, 0,     30, 90, B(34), 38,  46, 100, 1, 2,  0, 0, 0, 8},
     {0, 12, 0, 3, 0, 15, 10, 7}, {127, 60, 100, 40, 127, 90, 70, 50},
     {CAB(S_VCAEG, D_VCFMOD, 18), CAB(S_PITCH, D_VCFDEC, 30)}},
    {KIT_VER, 0, {44, B(-10), 70, 96, 2, B(40), 82, 1,   60, 0, 110, 20,    96, 40, B(-20), 46, 44, 100, 0, 2,  0, 0, 1, 8},
     {0, 5, -7, 12, 0, 3, -12, 7}, {127, 0, 80, 60, 0, 127, 40, 90},
     {CAB(S_VCO2, D_VCFMOD, 40), CAB(S_VCFEG, D_FM, -30)}},
    {KIT_VER, 0, {18, B(26), 52, 30,  0, B(20), 59, 0,   70, 120, 40, 40,   88, 30, B(16), 28,  30, 115, 0, 2,  1, 0, 1, 8},
     {0, 0, 0, 0, 0, 0, 0, 0}, {0, 0, 127, 0, 0, 30, 127, 20},
     {CAB(S_NOISE, D_VCO1, 6), CAB(S_VEL, D_VCADEC, 30)}},
    {KIT_VER, 0, {10, B(50), 72, 40,  0, B(44), 84, 1,   90, 0, 90, 0,      84, 70, B(10), 18,  18, 105, 0, 1,  0, 0, 0, 8},
     {12, 0, 19, 7, 24, -5, 14, 2}, {127, 90, 0, 110, 60, 0, 127, 80},
     {CAB(S_PITCH, D_VCFDEC, 40), CAB(S_VCAEG, D_VCO2, -24)}},
    {KIT_VER, 0, {6, B(0), 20, 0,     1, B(0), 20, 0,    110, 0, 0, 0,      58, 122, B(30), 20, 30, 120, 0, 2,  1, 1, 0, 8},
     {0, 0, 0, 0, 0, 0, 0, 0}, {127, 40, 90, 0, 100, 0, 127, 60},
     {CAB(S_VEL, D_VCFMOD, 30)}},
    {KIT_VER, 0, {70, B(-8), 24, 30,  0, B(-6), 31, 0,   120, 10, 110, 16,  40, 60, B(18), 90,  110, 95, 1, 5,  1, 0, 0, 4},
     {0, -5, 3, -2, 0, 0, 0, 0}, {127, 100, 110, 90, 0, 0, 0, 0},
     {CAB(S_VCAEG, D_FM, 40), CAB(S_VCO1, D_VCFMOD, 12)}},
    /* 9 DEEP KICK */
    {KIT_VER, 0, {64, B(38), 31, 0, 1, B(38), 31, 0, 120, 0, 0, 0, 58, 10, B(26), 52, 86, 120, 0, 2, 1, 1, 0, 8},
     {0, 0, 0, 0, 0, 0, 0, 0}, {127, 0, 0, 0, 127, 0, 0, 45},
     {{0}}},
    /* 10 PUNCH KICK */
    {KIT_VER, 0, {50, B(52), 33, 10, 1, B(50), 33, 0, 110, 10, 30, 0, 66, 24, B(30), 46, 74, 120, 0, 2, 1, 1, 0, 8},
     {0, 0, 0, 0, 0, 0, 0, 0}, {127, 0, 0, 100, 0, 0, 115, 0},
     {CAB(S_VEL, D_VCADEC, 16)}},
    /* 11 SNARE */
    {KIT_VER, 0, {52, B(14), 53, 0, 1, B(10), 60, 0, 60, 127, 30, 0, 118, 10, B(12), 60, 76, 118, 0, 2, 1, 1, 0, 8},
     {0, 0, 0, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 127, 0, 0, 35},
     {CAB(S_VEL, D_VCADEC, 20)}},
    /* 12 CLOSED HAT */
    {KIT_VER, 0, {20, B(0), 98, 70, 1, B(0), 103, 0, 40, 110, 50, 0, 112, 20, B(0), 30, 52, 120, 0, 2, 0, 0, 1, 8},
     {0, 0, 0, 0, 0, 0, 0, 0}, {100, 45, 110, 55, 100, 45, 127, 70},
     {CAB(S_VEL, D_VCADEC, 24)}},
    /* 13 OPEN HAT */
    {KIT_VER, 0, {20, B(0), 98, 80, 1, B(0), 103, 0, 50, 110, 60, 0, 108, 24, B(0), 30, 82, 120, 0, 2, 0, 0, 1, 8},
     {0, 0, 0, 0, 0, 0, 0, 0}, {0, 0, 127, 0, 0, 0, 127, 0},
     {{0}}},
    /* 14 COWBELL */
    {KIT_VER, 0, {20, B(0), 73, 0, 1, B(0), 80, 0, 90, 0, 80, 0, 92, 34, B(14), 50, 74, 86, 0, 2, 0, 0, 0, 8},
     {0, 0, 0, 0, 0, 0, 0, 0}, {127, 0, 90, 0, 127, 0, 90, 100},
     {CAB(S_VEL, D_VCADEC, 20)}},
    /* 15 RIM CLAVE */
    {KIT_VER, 0, {24, B(12), 80, 20, 1, B(6), 87, 0, 100, 8, 50, 0, 104, 30, B(10), 36, 58, 120, 0, 2, 1, 1, 0, 8},
     {0, 0, 0, 0, 0, 0, 0, 0}, {127, 0, 0, 110, 0, 0, 120, 0},
     {{0}}},
    /* 16 CONGA */
    {KIT_VER, 0, {44, B(8), 55, 0, 0, B(6), 62, 0, 115, 6, 20, 0, 78, 20, B(22), 50, 74, 118, 0, 2, 1, 1, 0, 8},
     {0, 0, 0, 5, 0, 0, 5, -3}, {127, 0, 55, 105, 0, 65, 115, 50},
     {CAB(S_VEL, D_VCADEC, 20)}},
    /* 17 TOM ROLL */
    {KIT_VER, 0, {66, B(16), 45, 0, 0, B(16), 52, 0, 115, 6, 50, 0, 70, 20, B(26), 58, 80, 118, 0, 2, 1, 1, 0, 8},
     {12, 12, 7, 7, 3, 3, 0, 0}, {120, 70, 120, 70, 120, 70, 127, 90},
     {{0}}},
    /* 18 ACID BASS */
    {KIT_VER, 0, {20, B(0), 33, 0, 0, B(0), 21, 0, 100, 0, 60, 0, 34, 96, B(34), 76, 88, 105, 0, 2, 0, 0, 0, 8},
     {0, 0, 12, 0, 3, 0, 10, 7}, {127, 60, 110, 0, 100, 70, 127, 90},
     {CAB(S_VEL, D_VCFMOD, 14)}},
    /* 19 RUBBER BASS */
    {KIT_VER, 0, {30, B(5), 33, 0, 0, B(0), 45, 0, 115, 0, 40, 0, 44, 40, B(24), 70, 92, 115, 0, 4, 1, 0, 0, 8},
     {0, 0, 7, 0, 10, 0, 5, 3}, {127, 0, 100, 80, 115, 0, 100, 90},
     {CAB(S_VCAEG, D_VCFMOD, 10)}},
    /* 20 MINOR ARP */
    {KIT_VER, 0, {20, B(0), 57, 0, 0, B(0), 45, 0, 90, 0, 70, 0, 54, 56, B(28), 72, 86, 105, 0, 2, 0, 0, 0, 8},
     {0, 3, 7, 12, 15, 12, 7, 3}, {127, 80, 100, 80, 120, 80, 100, 80},
     {{0}}},
    /* 21 DUB STAB */
    {KIT_VER, 0, {20, B(0), 57, 0, 0, B(0), 64, 0, 90, 0, 85, 0, 46, 50, B(30), 82, 98, 108, 0, 2, 0, 0, 0, 8},
     {0, 0, 0, 0, 0, 0, 3, 0}, {0, 0, 115, 0, 0, 0, 100, 0},
     {{0}}},
    /* 22 FM BELL */
    {KIT_VER, 0, {20, B(0), 86, 60, 0, B(0), 72, 0, 10, 0, 110, 0, 112, 10, B(0), 60, 104, 84, 0, 4, 1, 1, 0, 8},
     {0, 7, 12, 3, 10, 15, 7, 19}, {120, 80, 100, 80, 110, 90, 80, 100},
     {CAB(S_VCAEG, D_FM, 24)}},
    /* 23 LASER ZAP */
    {KIT_VER, 0, {74, B(56), 45, 30, 0, B(60), 52, 1, 60, 0, 110, 0, 90, 40, B(20), 66, 80, 90, 0, 2, 0, 0, 0, 8},
     {0, 0, 12, 0, -5, 0, 7, 0}, {127, 0, 90, 0, 110, 0, 100, 70},
     {{0}}},
    /* 24 INDUSTRIAL */
    {KIT_VER, 0, {58, B(24), 38, 90, 2, B(30), 50, 1, 60, 50, 110, 70, 76, 54, B(24), 60, 80, 100, 0, 2, 0, 0, 0, 8},
     {0, 0, -5, 7, 0, 12, -12, 3}, {127, 0, 80, 127, 0, 100, 0, 70},
     {CAB(S_NOISE, D_VCO2, 8), CAB(S_VCO1, D_VCFMOD, 20)}},
    /* 25 ROUND KICK */
    {KIT_VER, 0, {58, B(34), 29, 0, 1, B(30), 29, 0, 120, 0, 20, 0, 52, 8, B(22), 50, 80, 122, 0, 2, 1, 1, 0, 8},
     {0, 0, 0, 0, 0, 0, 0, 0}, {127, 0, 0, 0, 120, 0, 40, 0},
     {{0}}},
    /* 26 CLICK KICK */
    {KIT_VER, 0, {46, B(44), 30, 70, 1, B(58), 42, 0, 115, 0, 34, 0, 72, 14, B(34), 30, 72, 120, 0, 2, 1, 1, 0, 8},
     {0, 0, 0, 0, 0, 0, 0, 0}, {127, 0, 0, 50, 127, 0, 0, 0},
     {CAB(S_VCOEG, D_FM, 40)}},
    /* 27 DIRTY KICK */
    {KIT_VER, 0, {56, B(40), 31, 24, 1, B(40), 31, 0, 127, 20, 127, 0, 56, 40, B(30), 54, 82, 110, 0, 2, 0, 1, 0, 8},
     {0, 0, 0, 0, 0, 0, 0, 0}, {127, 0, 60, 0, 127, 0, 60, 90},
     {CAB(S_VCO1, D_VCFMOD, 10)}},
    /* 28 KICK N SNARE */
    {KIT_VER, 0, {50, B(34), 31, 0, 1, B(30), 31, 0, 88, 0, 30, 0, 58, 10, B(24), 52, 74, 120, 0, 2, 1, 1, 0, 8},
     {0, 0, 0, 0, 18, 0, 0, 0}, {127, 0, 0, 70, 127, 0, 100, 0},
     {CAB(S_PITCH, D_NOISE, 63), CAB(S_PITCH, D_VCFMOD, 63), CAB(S_PITCH, D_VCO1, 38)}},
    /* 29 BREAKBEAT */
    {KIT_VER, 0, {46, B(32), 32, 0, 1, B(28), 32, 0, 88, 2, 30, 0, 60, 14, B(22), 48, 70, 120, 0, 2, 1, 1, 0, 8},
     {0, 0, 18, 0, -4, 0, 18, 20}, {127, 0, 127, 0, 110, 120, 110, 45},
     {CAB(S_PITCH, D_NOISE, 63), CAB(S_PITCH, D_VCFMOD, 63), CAB(S_PITCH, D_VCO1, 38)}},
    /* 30 NOISE CLAP */
    {KIT_VER, 0, {20, B(0), 60, 0, 1, B(0), 67, 0, 0, 127, 0, 0, 80, 58, B(10), 44, 68, 120, 0, 2, 1, 1, 1, 8},
     {0, 0, 0, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 127, 0, 0, 0},
     {CAB(S_NOISE, D_VCFMOD, 30)}},
    /* 31 SHAKER */
    {KIT_VER, 0, {20, B(0), 90, 0, 1, B(0), 97, 0, 0, 127, 0, 0, 104, 40, B(-8), 50, 50, 122, 1, 2, 1, 1, 1, 8},
     {0, 0, 0, 0, 0, 0, 0, 0}, {70, 40, 120, 50, 70, 40, 127, 60},
     {CAB(S_VEL, D_VCADEC, 24)}},
    /* 32 RIDE */
    {KIT_VER, 0, {20, B(0), 93, 90, 1, B(0), 100, 1, 60, 40, 90, 0, 104, 30, B(0), 40, 92, 112, 0, 4, 0, 0, 1, 8},
     {0, 0, 0, 0, 0, 0, 0, 0}, {120, 70, 120, 70, 120, 70, 127, 90},
     {CAB(S_VEL, D_VCADEC, 10)}},
    /* 33 TALKING DRUM */
    {KIT_VER, 0, {62, B(12), 45, 0, 0, B(12), 33, 0, 110, 0, 60, 0, 52, 84, B(18), 62, 78, 112, 0, 2, 1, 1, 0, 8},
     {0, 0, 5, 0, -3, 7, 0, 3}, {127, 0, 90, 60, 120, 80, 0, 100},
     {CAB(S_VCO2, D_VCFMOD, 26), CAB(S_PITCH, D_VCODEC, 20)}},
    /* 34 CRAZY TOMS */
    {KIT_VER, 0, {64, B(20), 43, 46, 0, B(-24), 62, 1, 90, 4, 100, 0, 68, 34, B(24), 58, 70, 112, 0, 2, 1, 0, 0, 8},
     {12, -7, 5, 0, -12, 9, 2, -5}, {127, 70, 100, 0, 127, 80, 110, 90},
     {CAB(S_PITCH, D_VCADEC, 40), CAB(S_VEL, D_FM, 20)}},
    /* 35 TABLA */
    {KIT_VER, 0, {50, B(7), 52, 0, 0, B(-5), 64, 0, 115, 4, 40, 0, 74, 74, B(16), 44, 72, 116, 0, 2, 1, 1, 0, 8},
     {0, 7, 0, -5, 0, 12, 7, 0}, {127, 60, 80, 120, 0, 90, 110, 50},
     {CAB(S_VEL, D_VCADEC, 24), CAB(S_PITCH, D_VCODEC, -30)}},
    /* 36 WOODBLOCK */
    {KIT_VER, 0, {16, B(6), 84, 30, 0, B(4), 91, 0, 110, 0, 60, 0, 96, 60, B(8), 30, 54, 120, 0, 2, 1, 1, 0, 8},
     {0, 0, -5, 0, 0, -5, 0, -9}, {127, 0, 100, 90, 0, 110, 0, 90},
     {{0}}},
    /* 37 ZAP TOM */
    {KIT_VER, 0, {56, B(56), 40, 0, 0, B(63), 40, 0, 100, 0, 100, 0, 74, 30, B(20), 56, 72, 112, 0, 2, 1, 0, 0, 8},
     {0, 0, 7, 0, 0, 12, 0, -5}, {127, 0, 0, 100, 0, 0, 120, 70},
     {{0}}},
    /* 38 TIN CAN */
    {KIT_VER, 0, {24, B(3), 74, 80, 2, B(9), 67, 0, 40, 10, 120, 0, 84, 66, B(16), 46, 66, 108, 0, 2, 0, 1, 1, 8},
     {0, 4, -3, 0, 8, 0, -7, 2}, {127, 50, 0, 90, 120, 0, 70, 100},
     {CAB(S_VCFEG, D_FM, -40)}},
    /* 39 BONGO RUN */
    {KIT_VER, 0, {40, B(9), 60, 0, 0, B(9), 67, 0, 118, 4, 20, 0, 84, 24, B(16), 42, 64, 120, 0, 1, 1, 1, 0, 8},
     {0, 0, 5, 0, 7, 5, 0, -3}, {127, 60, 100, 60, 120, 70, 100, 50},
     {CAB(S_VEL, D_VCADEC, 20)}},
    /* 40 HAT MACHINE */
    {KIT_VER, 0, {20, B(0), 96, 96, 1, B(0), 101, 1, 30, 120, 50, 0, 112, 20, B(0), 30, 48, 122, 0, 2, 0, 0, 1, 8},
     {0, 0, 24, 0, 0, 6, 24, 0}, {110, 60, 127, 60, 110, 70, 120, 50},
     {CAB(S_PITCH, D_VCADEC, 34)}},
    /* 41 SEQ BASS */
    {KIT_VER, 0, {30, B(0), 33, 0, 0, B(0), 33, 0, 100, 0, 100, 0, 44, 50, B(24), 66, 84, 108, 0, 2, 0, 0, 0, 8},
     {0, 0, 3, 0, 5, 0, -2, -5}, {127, 70, 110, 0, 120, 80, 100, 90},
     {{0}}},
    /* 42 OCTAVE BASS */
    {KIT_VER, 0, {30, B(0), 33, 0, 0, B(0), 33, 0, 110, 0, 70, 0, 46, 34, B(28), 58, 76, 110, 0, 2, 0, 1, 0, 8},
     {0, 12, 0, 12, 3, 15, -2, 10}, {127, 90, 127, 90, 127, 90, 127, 90},
     {{0}}},
    /* 43 SYNC BASS */
    {KIT_VER, 0, {72, B(0), 33, 0, 0, B(24), 45, 1, 40, 0, 120, 0, 66, 30, B(16), 70, 86, 104, 0, 2, 0, 0, 0, 8},
     {0, 0, 0, 7, 0, 0, 10, 12}, {127, 0, 90, 110, 0, 80, 120, 70},
     {CAB(S_VEL, D_VCO2, 12)}},
    /* 44 GROWL BASS */
    {KIT_VER, 0, {60, B(0), 33, 20, 0, B(0), 45, 0, 110, 0, 90, 0, 40, 56, B(12), 80, 98, 108, 1, 4, 0, 0, 0, 8},
     {0, 0, 3, 3, -2, -2, 5, 7}, {127, 90, 120, 90, 127, 90, 110, 100},
     {CAB(S_VCO2, D_VCFMOD, 16)}},
    /* 45 FM BASS */
    {KIT_VER, 0, {50, B(0), 45, 30, 0, B(0), 33, 0, 30, 0, 120, 0, 72, 16, B(16), 60, 84, 110, 0, 2, 1, 1, 0, 8},
     {0, 0, 12, 0, 0, 10, 0, 7}, {127, 60, 100, 0, 120, 110, 0, 90},
     {CAB(S_VCFEG, D_FM, 40)}},
    /* 46 DUB SUB */
    {KIT_VER, 0, {40, B(5), 33, 0, 0, B(0), 33, 0, 122, 0, 20, 0, 46, 10, B(8), 70, 104, 120, 0, 4, 1, 1, 0, 8},
     {0, 0, 0, -5, 3, 0, -2, 0}, {127, 0, 90, 110, 120, 0, 110, 0},
     {{0}}},
    /* 47 SQUELCH */
    {KIT_VER, 0, {20, B(0), 45, 0, 0, B(0), 45, 0, 127, 0, 0, 0, 26, 112, B(42), 64, 82, 108, 0, 2, 0, 0, 0, 8},
     {0, 0, 12, -12, 0, 3, 1, 0}, {90, 60, 127, 80, 70, 127, 110, 60},
     {CAB(S_VEL, D_VCFDEC, 20)}},
    /* 48 TRIPLET BASS */
    {KIT_VER, 0, {30, B(0), 33, 0, 0, B(0), 40, 0, 110, 0, 50, 0, 42, 54, B(30), 62, 80, 110, 0, 3, 0, 0, 0, 6},
     {0, 0, 12, 0, 7, 10, 0, 0}, {127, 80, 100, 120, 80, 100, 0, 0},
     {{0}}},
    /* 49 MUSIC BOX */
    {KIT_VER, 0, {20, B(0), 81, 26, 0, B(0), 93, 0, 100, 0, 40, 0, 112, 10, B(0), 60, 90, 104, 0, 4, 1, 1, 0, 8},
     {0, 4, 7, 12, 11, 7, 4, 2}, {120, 80, 95, 110, 80, 100, 80, 90},
     {{0}}},
    /* 50 KALIMBA */
    {KIT_VER, 0, {24, B(2), 69, 16, 0, B(0), 88, 0, 115, 0, 36, 0, 82, 30, B(20), 46, 84, 112, 0, 2, 1, 1, 0, 8},
     {0, 7, 3, 12, 10, 7, 15, 3}, {127, 70, 100, 80, 120, 70, 110, 80},
     {{0}}},
    /* 51 PENTA PLUCK */
    {KIT_VER, 0, {20, B(0), 57, 0, 0, B(0), 57, 0, 90, 0, 90, 0, 56, 44, B(34), 50, 78, 108, 0, 2, 0, 1, 0, 8},
     {0, 3, 5, 7, 10, 12, 15, 10}, {127, 0, 100, 80, 0, 120, 90, 100},
     {{0}}},
    /* 52 FIFTHS */
    {KIT_VER, 0, {20, B(0), 45, 0, 0, B(0), 52, 0, 100, 0, 100, 0, 50, 40, B(26), 74, 96, 104, 0, 4, 0, 0, 0, 8},
     {0, 3, -2, 5, 0, 7, 3, -4}, {127, 100, 110, 100, 127, 100, 110, 100},
     {{0}}},
    /* 53 CHIP ARP */
    {KIT_VER, 0, {20, B(0), 69, 0, 0, B(0), 69, 0, 120, 0, 0, 0, 120, 0, B(0), 50, 66, 76, 0, 0, 0, 0, 0, 6},
     {0, 4, 7, 12, 7, 4, 0, 0}, {127, 110, 110, 127, 110, 110, 0, 0},
     {{0}}},
    /* 54 GLASS */
    {KIT_VER, 0, {20, B(0), 77, 50, 0, B(0), 84, 0, 0, 0, 120, 0, 118, 6, B(0), 60, 98, 84, 0, 2, 1, 1, 0, 8},
     {0, 0, 7, 0, 12, 3, 0, 10}, {120, 0, 0, 90, 0, 0, 100, 0},
     {CAB(S_VEL, D_FM, 20), CAB(S_VCAEG, D_FM, 20)}},
    /* 55 WHISTLE */
    {KIT_VER, 0, {20, B(0), 57, 0, 0, B(0), 57, 0, 16, 6, 0, 0, 61, 127, B(0), 60, 98, 112, 1, 4, 1, 1, 0, 8},
     {0, 3, 5, 7, 3, 0, -2, 5}, {127, 100, 110, 127, 100, 110, 100, 90},
     {CAB(S_PITCH, D_VCFMOD, 21)}},
    /* 56 SYNC LEAD */
    {KIT_VER, 0, {84, B(0), 57, 0, 0, B(30), 64, 1, 20, 0, 120, 0, 100, 10, B(0), 60, 92, 82, 0, 4, 0, 0, 0, 8},
     {0, 3, 7, 10, 12, 10, 7, -2}, {127, 100, 110, 120, 127, 90, 110, 100},
     {{0}}},
    /* 57 CUTOFF FM */
    {KIT_VER, 0, {30, B(0), 45, 0, 1, B(12), 57, 0, 90, 0, 20, 0, 66, 70, B(12), 62, 84, 108, 0, 2, 1, 0, 0, 8},
     {0, 5, -7, 12, 3, -12, 7, 0}, {127, 70, 100, 120, 60, 110, 90, 80},
     {CAB(S_VCO2, D_VCFMOD, 40), CAB(S_PITCH, D_VCO2, 32)}},
    /* 58 GHOST FILTER */
    {KIT_VER, 0, {20, B(0), 40, 0, 1, B(0), 28, 0, 0, 14, 16, 0, 62, 127, B(0), 70, 104, 122, 1, 4, 1, 1, 0, 8},
     {0, 7, -5, 12, 3, -2, 10, -12}, {120, 100, 110, 90, 120, 100, 110, 90},
     {CAB(S_PITCH, D_VCFMOD, 42), CAB(S_VCO2, D_VCFMOD, 5)}},
    /* 59 WATER DROPS */
    {KIT_VER, 0, {36, B(-30), 88, 0, 0, B(-24), 95, 0, 110, 0, 30, 0, 104, 40, B(0), 40, 62, 114, 0, 1, 1, 1, 0, 8},
     {0, 7, -5, 12, 3, -9, 16, -2}, {120, 0, 80, 110, 0, 60, 127, 90},
     {CAB(S_PITCH, D_VCODEC, 30)}},
    /* 60 ROBOT TALK */
    {KIT_VER, 0, {60, B(10), 40, 54, 2, B(20), 59, 0, 60, 10, 120, 30, 60, 96, B(14), 64, 82, 100, 0, 2, 0, 0, 0, 8},
     {0, 7, -5, 10, 3, -12, 12, 5}, {127, 90, 0, 110, 80, 120, 0, 100},
     {CAB(S_VCO2, D_VCFMOD, 14), CAB(S_VCFEG, D_VCO2, -20)}},
    /* 61 WIND */
    {KIT_VER, 0, {20, B(0), 45, 0, 1, B(0), 45, 0, 0, 127, 0, 20, 58, 88, B(14), 108, 116, 127, 1, 5, 1, 1, 0, 8},
     {0, 7, 3, 12, -5, 5, 10, -3}, {110, 90, 120, 100, 90, 127, 100, 110},
     {CAB(S_PITCH, D_VCFMOD, 30)}},
    /* 62 RADIO */
    {KIT_VER, 0, {50, B(0), 70, 110, 2, B(-20), 86, 0, 30, 24, 110, 70, 90, 70, B(-16), 70, 74, 80, 0, 0, 0, 0, 1, 7},
     {0, 14, -9, 5, -17, 20, 3, 0}, {127, 60, 110, 0, 90, 120, 70, 0},
     {CAB(S_NOISE, D_VCO2, 24), CAB(S_VCO1, D_VCFMOD, 30)}},
    /* 63 SLOW PULSE */
    {KIT_VER, 0, {90, B(-5), 33, 12, 0, B(7), 40, 0, 110, 0, 100, 0, 38, 60, B(30), 98, 112, 104, 1, 5, 0, 0, 0, 4},
     {0, 3, -4, -2, 0, 0, 0, 0}, {127, 110, 120, 110, 0, 0, 0, 0},
     {CAB(S_VCFEG, D_FM, 14), CAB(S_VCAEG, D_VCFMOD, 10)}},
    /* 64 CHAOS */
    {KIT_VER, 0, {52, B(-30), 50, 90, 0, B(40), 62, 1, 70, 40, 110, 40, 70, 80, B(-24), 60, 70, 84, 0, 1, 0, 1, 1, 7},
     {0, 19, -12, 7, -20, 14, 3, 0}, {127, 80, 110, 60, 120, 90, 100, 0},
     {CAB(S_NOISE, D_VCO1, 6), CAB(S_VCFEG, D_FM, -50), CAB(S_VCO2, D_VCFMOD, 36), CAB(S_PITCH, D_VCADEC, 40)}},
};

/* what survives a power-off: the panel's own settings and the kit as it is now */
#define SET_VER 4u
#define F_SPK_OFF 2u                            /* set.flags: the speaker and the phones silent (bit 0 is left free) */
static struct { uint8_t ver, oct, ch, sync_int, tempo, slot, edited, flags; kit_t kit; } set;
/* and behind them in the same sector (an older firmware reads the above as ever): the working kit's extras and the chain,
 * up to 8 kits that play one after the other, each REPEATS times */
#define SEQ_VER 1u
#define NCHAIN 8u
#define REPS_MAX 16u
typedef struct { uint8_t kit, reps; } chent_t;
static struct { uint8_t ver, on, n, spare; kext_t ext; chent_t e[NCHAIN]; } seq;

/* ================================================================ the voice (the audio ISR) */
#define ONE (1 << 30)                           /* envelopes: Q30 */
static volatile uint8_t vp[NP];                 /* the parameters as the ISR reads them: the main loop writes */
static volatile int8_t vpitch[8];
static volatile uint8_t vvel[8];
static volatile uint8_t vcab_s[NCAB], vcab_d[NCAB];   /* the cables as the ISR reads them */
static volatile int8_t vcab_a[NCAB];
static volatile int32_t kbd_tr;                 /* a held key's transpose, semitones */
static volatile uint8_t vst[8], vswing;         /* CHANCE and RATCHET, SWING (kext_t) */
static uint32_t rat_n;                          /* ratchet hits still to come in this step */
static volatile uint32_t seq_pos, seq_hits, snd_on;   /* ISR writes: the step, steps played, the VCA open */
/* the main loop's requests: a ring, the main loop writes the entry and then rq_w */
enum { T_STEP, T_CUR, T_ADV, T_RESET, T_NOTE };
static volatile uint8_t rq_kind[8], rq_a[8], rq_v[8];
static volatile int8_t rq_t[8];
static volatile uint32_t rq_w;
static uint32_t rq_r;
/* the ISR's own */
static uint32_t ph1, ph2, rnd = 0x1234567u, vstage = 1, first = 1;
static int32_t ly1, ly2, ly3, ly4, env_vco, env_vcf, env_vca, hit_vel, hit_seq, hit_tr;
static int32_t vel_g;                           /* the velocity as the VCA has it: glides to hit_vel in 0.7 ms under a sounding note */
static int32_t last_o1, last_o2, trg;           /* the VCOs' last samples, the TRIG jack's pulse (control steps) */

static void push(uint32_t kind, uint32_t a, uint32_t v, int32_t t)   /* (main loop only) */
{
    uint32_t i = rq_w % 8u;
    if (rq_w - rq_r >= 8u) return;              /* full: dropped */
    rq_kind[i] = (uint8_t)kind; rq_a[i] = (uint8_t)a; rq_v[i] = (uint8_t)v; rq_t[i] = (int8_t)t;
    rq_w = rq_w + 1u;
}

static void hit(uint32_t step, uint32_t vel, int32_t tr)   /* step 8: no sequencer pitch */
{
    hit_seq = step < 8u ? vpitch[step] : 0;
    hit_tr = tr;
    rat_n = 0;
    trg = 3;                                    /* ~0.5 ms high */
    hit_vel = (int32_t)(vel * 258u);            /* 127 -> 32766 */
    env_vco = ONE;
    env_vcf = ONE;
    vstage = 0;                                 /* the VCA attacks from where it is */
    seq_hits++;
}

#include "pochwerk_seq.h"                           /* the sequencer: steps, swing, chance, ratchets, the chain */
#define CLOCK_TICK(tick, ofs) app_tick(tick, ofs)
#include "kit_clock.h"
#include "kit_fx.h"
/* where: cable i's spare byte has setting i (0..7). TIME needs 3 bits of its byte and PING 1: DAMPING is above PING, SIZE's
 * bits 0..4 above TIME, its 5 and 6 on top of FEEDBACK and TONE; the reverb's MIX is in the kit's pad byte; DRIVE's 5 bits on top of DMIX, RATE, DEPTH, CMIX and of the pad */
static uint32_t fx_get(const kit_t *k, uint32_t i)
{
    uint32_t v;
    if (i == X_RMIX) v = k->pad;
    else if (i == X_DRIVE) return (uint32_t)(k->cab[X_DMIX].fx >> 7) | (uint32_t)(k->cab[X_RATE].fx >> 7) << 1 | (uint32_t)(k->cab[X_DEPTH].fx >> 7) << 2 |
                                  (uint32_t)(k->cab[X_CMIX].fx >> 7) << 3 | (uint32_t)(k->pad >> 7) << 4;
    else if (i == X_DAMP) v = k->cab[X_PING].fx >> 1;
    else if (i == X_SIZE) v = (uint32_t)k->cab[X_TIME].fx >> 3 | (uint32_t)(k->cab[X_FB].fx >> 7) << 5 | (uint32_t)(k->cab[X_TONE].fx >> 7) << 6;
    else v = k->cab[i].fx;
    v = (v & FX_HI[i]) ^ FX_DEF[i];             /* (FX_HI: all ones) */
    return v;
}
static void fx_put(kit_t *k, uint32_t i, int32_t v)
{
    uint32_t x = (uint32_t)(v < 0 ? 0 : v > FX_HI[i] ? FX_HI[i] : v) ^ FX_DEF[i];
    if (i == X_RMIX) k->pad = (uint8_t)((k->pad & 128u) | x);
    else if (i == X_DRIVE) {
        k->pad = (uint8_t)((k->pad & 127u) | (x >> 4 & 1u) << 7);
        for (i = 0; i < 4u; i++) k->cab[X_DMIX + i].fx = (uint8_t)((k->cab[X_DMIX + i].fx & 127u) | (x >> i & 1u) << 7);
    }
    else if (i == X_DAMP) k->cab[X_PING].fx = (uint8_t)((k->cab[X_PING].fx & 1u) | x << 1);
    else if (i == X_SIZE) {
        k->cab[X_TIME].fx = (uint8_t)((k->cab[X_TIME].fx & 7u) | x << 3);
        k->cab[X_FB].fx = (uint8_t)((k->cab[X_FB].fx & 127u) | (x >> 5 & 1u) << 7);
        k->cab[X_TONE].fx = (uint8_t)((k->cab[X_TONE].fx & 127u) | (x >> 6 & 1u) << 7);
    } else k->cab[i].fx = (uint8_t)((k->cab[i].fx & ~(uint32_t)FX_HI[i]) | x);
}

static void note_in(uint32_t on, uint32_t note, uint32_t vel);
static void all_off(void) { kbd_tr = 0; }
#define MIDI_NOTE(on, note, vel) note_in(on, note, vel)
#define MIDI_PANIC() all_off()
static void cc_in(uint32_t n, uint32_t v);
#define MIDI_CC(n, v) cc_in(n, v)
#include "kit_midi.h"

static uint32_t note_inc(int32_t p)             /* pitch, 1/256 semitone (MIDI note << 8) -> phase step */
{
    uint32_t n, f, a, b;
    if (p < 0) p = 0;
    if (p > 135 * 256) p = 135 * 256;
    n = (uint32_t)p >> 8; f = (uint32_t)p & 255u;
    a = NOTE_INC[n]; b = NOTE_INC[n + 1u];
    return a + ((b - a) >> 8) * f;
}
static int32_t cut_g(int32_t p)                 /* cutoff, 1/256 semitone -> the ladder's gain, Q16 */
{
    uint32_t n, f;
    int32_t a, b;
    if (p < 0) p = 0;
    if (p > 142 * 256) p = 142 * 256;
    n = (uint32_t)p >> 8; f = (uint32_t)p & 255u;
    a = CUT_G[n]; b = CUT_G[n + 1u];
    a += ((b - a) * (int32_t)f) >> 8;
    return a > 51000 ? 51000 : a;              /* the unit delay in the feedback: above ~0.78 the ladder would sing at fs/2 */
}
static int32_t sat(int32_t x)                   /* a soft clip, Q15: x - 4/27 x^3, flat at +-1.5 -> +-1 */
{
    int32_t x2, x3;
    if (x > 49152) x = 49152;
    else if (x < -49152) x = -49152;
    x2 = ((x >> 1) * (x >> 1)) >> 13;            /* (x * x would overflow at 1.5) */
    x3 = (x2 * (x >> 1)) >> 14;
    return x - ((x3 * 4855) >> 15);
}
static int32_t blep(uint32_t t, uint32_t dt)    /* a polyBLEP, t and dt in 1/65536 of a cycle, Q15 */
{
    int32_t x;
    if (t < dt) { x = (int32_t)((t << 15) / dt); return 2 * x - ((x * x) >> 15) - 32768; }
    if (t > 65536u - dt) { x = -(int32_t)(((65536u - t) << 15) / dt); return ((x * x) >> 15) + 2 * x + 32768; }
    return 0;
}
static int32_t osc(uint32_t ph, uint32_t inc, uint32_t tri)
{
    uint32_t u = ph >> 16, dt;
    int32_t s;
    if (tri) return u < 32768u ? (int32_t)(u * 2u) - 32768 : 98303 - (int32_t)(u * 2u);
    s = u < 32768u ? 32767 : -32767;
    dt = inc >> 16;
    if (dt) s += blep(u, dt) - blep((u + 32768u) & 65535u, dt);
    return s;
}
static int32_t clampi(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

/* the cables to the effects: once a control step the OUT jacks add up here, the effects get the mean over a block. The
 * jacks go on in silence, or an effect would stay where the voice left it: the envelopes fall, VELO and PITCH hold */
static const uint8_t D_FX[NDST - D_XFB] = {X_FB, X_TONE, X_DMIX, X_RATE, X_DEPTH, X_CMIX, X_SIZE, X_DAMP, X_RMIX, X_DRIVE};
static int32_t fx_acc[NDST - D_XFB];
static uint32_t fx_acn, fx_trg;
static uint32_t cab_fx(uint32_t ci) { return vcab_s[ci] - 1u < NSRC && vcab_d[ci] - 1u - D_VOICE < NDST - D_VOICE && vcab_a[ci]; }
static void fx_cables(const int32_t *src)
{
    uint32_t ci;
    for (ci = 0; ci < NCAB; ci++) {
        uint32_t cs = vcab_s[ci] - 1u, cd = vcab_d[ci] - 1u - D_VOICE;
        int32_t v;
        if (cs >= NSRC || cd >= NDST - D_VOICE) continue;
        v = cs == S_TRIG ? (fx_trg ? 32767 : 0) : src[cs];   /* (TRIG: held for 50 ms, 0.5 would be lost on them) */
        fx_acc[cd] += (v * (int32_t)vcab_a[ci]) >> 10;   /* 4 bits less: up to 16 full cables and steps fit */
    }
    if (fx_trg) fx_trg--;
    fx_acn++;
}
static void fx_mod(void)                        /* the block's mean -> fx_in, knob steps in Q8 (a full cable: all of the knob's way) */
{
    uint32_t i, on = 0;
    for (i = 0; i < NCAB; i++) if (cab_fx(i)) on |= 1u << D_FX[vcab_d[i] - 1u - D_VOICE];
    for (i = 0; i < NDST - D_VOICE; i++) {
        fx_in[D_FX[i]] = fx_acn ? clampi(fx_acc[i] / (int32_t)fx_acn, -2048, 2048) * FX_HI[D_FX[i]] / 8 : 0;
        fx_acc[i] = 0;
    }
    fx_acn = 0;
    fx_on = on;
}

/* the editor's oscilloscope: SC_N points of sc_div frames each (their mean), from where the sound rises through 0, or
 * after 50 ms without that. The main loop arms it (sc_st 1) and takes the points (3) */
#define SC_N 160u
static uint8_t sc_buf[SC_N];
static volatile uint32_t sc_st, sc_div = 4;
static uint32_t sc_n, sc_c, sc_wait;
static int32_t sc_sum, sc_last;
static void scope(const int32_t *o, uint32_t n)
{
    uint32_t j;
    for (j = 0; j < n && sc_st < 3u; j++) {
        int32_t x = (o[2u * j] + o[2u * j + 1u]) >> 1;
        if (sc_st == 1u) {
            if ((sc_last < 0 && x >= 0) || ++sc_wait > 2205u) { sc_st = 2; sc_n = sc_c = 0; sc_sum = 0; }
            sc_last = x;
        }
        if (sc_st == 2u) {
            sc_sum += x;
            if (++sc_c >= sc_div) {
                sc_buf[sc_n] = (uint8_t)clampi((sc_sum / (int32_t)sc_c >> 9) + 64, 0, 127);
                sc_c = 0; sc_sum = 0;
                if (++sc_n >= SC_N) sc_st = 3;
            }
        }
    }
}
static uint32_t scope_take(uint8_t *d, uint32_t div)   /* (main loop) the points -> d, how many (0: not there yet) */
{
    uint32_t st = sc_st, i;
    if (st == 3u) for (i = 0; i < SC_N; i++) d[i] = sc_buf[i];
    if (st == 3u || !st) { sc_div = div ? div : 1u; sc_wait = 0; sc_last = 0; sc_st = 1; }
    return st == 3u ? SC_N : 0u;
}

#define SUB 8u                                  /* frames a control step: pitch, cutoff, the VCO and VCF envelopes */
static void app_audio(int32_t *out, uint32_t n)
{
    uint32_t i, j, fxc = 0;
    int32_t bend, mvol, vol, k, inscale;
    clock_audio(n);                             /* the transport first: it queues the steps (app_tick) */
    seq_transport();
    while (rq_r != rq_w) {                      /* the panel's and MIDI's hits */
        uint32_t q = rq_r % 8u, a = rq_a[q], len = vp[P_LEN];
        if (len < 1u || len > 8u) len = 8;
        switch (rq_kind[q]) {
        case T_STEP: seq_pos = a % 8u; first = 0; hit(a % 8u, (uint32_t)vvel[a % 8u] * rq_v[q] / 127u, kbd_tr); ratchet(a % 8u, (uint32_t)vvel[a % 8u] * rq_v[q] / 127u, seq_now, step_frames()); break;
        case T_CUR: hit(seq_pos, vvel[seq_pos % 8u] ? vvel[seq_pos % 8u] : 127u, kbd_tr); break;
        case T_ADV: seq_pos = first ? 0u : (seq_pos + 1u) % len; first = 0; hit(seq_pos, vvel[seq_pos], kbd_tr); ratchet(seq_pos, vvel[seq_pos], seq_now, step_frames()); break;
        case T_RESET: first = 1; break;
        case T_NOTE: hit(8, rq_v[q], rq_t[q]); break;
        }
        rq_r++;
    }
    for (i = 0; i < NCAB; i++) fxc |= cab_fx(i);
    bend = bend_q12() >> 4;                     /* 1/256 semitone */
    mvol = midi_vol_q15();
    vol = (int32_t)vp[P_VOLUME] * vp[P_VOLUME] * 2;   /* a square law, Q15 */
    k = (int32_t)vp[P_RESO] * 139;              /* feedback, Q12: 0 .. 4.3 */
    inscale = 4096 + (k >> 2);                  /* the ladder loses its bass with resonance: some of it back */
    for (i = 0; i < n; i += SUB) {
        int32_t evco, evcf, sq, p1, p2, c, g, nz, l1, l2, ln, fm, eg1, eg2, hv, vca_cv;
        int32_t src[NSRC], acc[D_VOICE] = {0};
        uint32_t inc1, inc2, w1, w2, sync, hp, d8, d1, atk, ci, vca_patched = 0;
        seq_due(seq_now + i + SUB);
        for (ci = 0; ci < NCAB; ci++)
            if (vcab_s[ci] && vcab_d[ci] == 1u + D_VCA && vcab_a[ci]) vca_patched = 1;
        if (vstage && !env_vca && !vca_patched) {   /* silent: nothing to render */
            snd_on = 0;
            last_o1 = last_o2 = 0;
            if (fxc) {
                env_vco = (int32_t)(((uint64_t)(uint32_t)env_vco * DECAY8[vp[P_VCO_DEC] & 127u]) >> 32);   /* (a hit sets them anew) */
                env_vcf = (int32_t)(((uint64_t)(uint32_t)env_vcf * DECAY8[vp[P_VCF_DEC] & 127u]) >> 32);
                memset(src, 0, sizeof src);
                src[S_VCFEG] = env_vcf >> 15; src[S_VCOEG] = env_vco >> 15; src[S_VEL] = hit_vel; src[S_PITCH] = hit_seq * 1365;
                fx_cables(src);
            }
            continue;                           /* (vel_g: set below, when a hit ends the silence) */
        }
        snd_on = 1;
        /* the patchbay: the OUT jacks now, Q15, summed into the IN jacks through each cable's attenuverter */
        rnd ^= rnd << 13; rnd ^= rnd >> 17; rnd ^= rnd << 5;
        nz = (int32_t)rnd >> 16;
        src[S_VCAEG] = env_vca >> 15; src[S_VCFEG] = env_vcf >> 15; src[S_VCOEG] = env_vco >> 15;
        src[S_VCO1] = last_o1; src[S_VCO2] = last_o2; src[S_VEL] = hit_vel; src[S_PITCH] = hit_seq * 1365;
        src[S_NOISE] = nz; src[S_TRIG] = trg > 0 ? 32767 : 0;
        if (trg == 3) fx_trg = 276;
        if (trg > 0) trg--;
        if (fxc) fx_cables(src);
        for (ci = 0; ci < NCAB; ci++) {
            uint32_t cs = vcab_s[ci], cd = vcab_d[ci];
            if (cs - 1u < NSRC && cd - 1u < D_VOICE) acc[cd - 1u] += (src[cs - 1u] * (int32_t)vcab_a[ci]) >> 6;
        }
        for (ci = 0; ci < D_VOICE; ci++) acc[ci] = clampi(acc[ci], -65535, 65535);
        hv = clampi(hit_vel + acc[D_VEL], 0, 32767);
        vca_cv = acc[D_VCA];
        if (!env_vca) vel_g = hit_vel;          /* from silence: no glide */
        /* the control step */
        sq = hit_seq * 256 + hit_tr * 256 + bend;
        evco = (int32_t)(((env_vco >> 15) * hv) >> 15);   /* Q15, the velocity scales every envelope */
        evcf = (int32_t)(((env_vcf >> 15) * hv) >> 15);
        eg1 = (int32_t)vp[P_VCO1_EG] - 64; eg2 = (int32_t)vp[P_VCO2_EG] - 64;
        p1 = (int32_t)vp[P_VCO1_FREQ] * 256 + (vp[P_PMOD] == 0u ? sq : hit_tr * 256 + bend) + ((evco * eg1) >> 7);
        p2 = (int32_t)vp[P_VCO2_FREQ] * 256 + (vp[P_PMOD] != 1u ? sq : hit_tr * 256 + bend) + ((evco * eg2) >> 7);
        p1 += (acc[D_VCO1] * 3) >> 3;           /* a full cable: +-48 semitones */
        p2 += (acc[D_VCO2] * 3) >> 3;
        inc1 = note_inc(p1); inc2 = note_inc(p2);
        c = ((int32_t)vp[P_CUTOFF] + 8) * 256 + ((evcf * ((int32_t)vp[P_VCF_EG] - 64) * 3) >> 8)
          + ((nz * (int32_t)vp[P_NOISE_VCF]) >> 9) + ((acc[D_VCFMOD] * 9) >> 4);   /* (+-72 semitones) */
        g = cut_g(c);
        d8 = DECAY8[clampi((int32_t)vp[P_VCO_DEC] + (acc[D_VCODEC] >> 9), 0, 127)];   /* (+-64 knob steps) */
        env_vco = (int32_t)(((uint64_t)(uint32_t)env_vco * d8) >> 32);
        d8 = DECAY8[clampi((int32_t)vp[P_VCF_DEC] + (acc[D_VCFDEC] >> 9), 0, 127)];
        env_vcf = (int32_t)(((uint64_t)(uint32_t)env_vcf * d8) >> 32);
        d1 = DECAY1[clampi((int32_t)vp[P_VCA_DEC] + (acc[D_VCADEC] >> 9), 0, 127)];
        atk = vp[P_VCA_ATK] ? (uint32_t)ONE / 2646u : (uint32_t)ONE / 30u;   /* 60 ms, 0.7 ms */
        w1 = vp[P_VCO1_WAVE]; w2 = vp[P_VCO2_WAVE]; sync = vp[P_SYNC]; hp = vp[P_VCF_MODE];
        l1 = vp[P_VCO1_LVL]; l2 = vp[P_VCO2_LVL];
        ln = clampi((int32_t)vp[P_NOISE_LVL] + ((acc[D_NOISE] * 127) >> 15), 0, 127);
        fm = clampi((int32_t)vp[P_FM] + ((acc[D_FM] * 127) >> 15), 0, 127);
        for (j = i; j < i + SUB && j < n; j++) {
            int32_t o1, o2, x, u, y, s, amp;
            int64_t i2;
            uint32_t old = ph1;
            ph1 += inc1;
            o1 = osc(ph1, inc1, w1);
            i2 = (int64_t)inc2 + ((((int64_t)inc2) * ((o1 * fm) >> 5)) >> 15);   /* 1>2 FM, up to +-4x */
            if (i2 > 0x7FFFFFFF) i2 = 0x7FFFFFFF;
            if (i2 < -0x7FFFFFFF) i2 = -0x7FFFFFFF;
            if (sync && ph1 < old) ph2 = 0;     /* VCO 1 wrapped: VCO 2 starts over */
            else ph2 += (uint32_t)(int32_t)i2;
            o2 = osc(ph2, (uint32_t)(i2 < 0 ? -i2 : i2), w2);
            rnd ^= rnd << 13; rnd ^= rnd >> 17; rnd ^= rnd << 5;
            nz = (int32_t)rnd >> 16;
            x = (o1 * l1 + o2 * l2 + nz * ln) >> 7;   /* the mixer: up to ~3x full scale, the ladder clips it */
            x = (x * inscale) >> 12;
            /* the ladder */
            u = sat(x - (int32_t)(((int64_t)k * ly4) >> 12));
            ly1 += (int32_t)(((int64_t)g * (u - ly1)) >> 16);
            ly2 += (int32_t)(((int64_t)g * (ly1 - ly2)) >> 16);
            ly3 += (int32_t)(((int64_t)g * (ly2 - ly3)) >> 16);
            ly4 += (int32_t)(((int64_t)g * (ly3 - ly4)) >> 16);
            y = hp ? u - 4 * ly1 + 6 * ly2 - 4 * ly3 + ly4 : ly4;
            /* the VCA */
            if (!vstage) { env_vca += (int32_t)atk; if (env_vca >= ONE) { env_vca = ONE; vstage = 1; } }
            else if (env_vca) {
                env_vca = (int32_t)(((uint64_t)(uint32_t)env_vca * d1) >> 32);
                if (env_vca < 16384) env_vca = 0;
            }
            if (vel_g != hit_vel) vel_g += clampi(hit_vel - vel_g, -1092, 1092);   /* (a jump here is a click) */
            amp = clampi((((env_vca >> 15) * clampi(vel_g + acc[D_VEL], 0, 32767)) >> 15) + vca_cv, 0, 32767);   /* the VCA CV jack adds to the EG */
            last_o1 = o1; last_o2 = o2;
            y = clampi(y, -65535, 65535);
            s = (y * amp) >> 15;
            s = (s * vol) >> 15;
            s = (s * mvol) >> 15;
            s = (sat((s * 3) >> 1) * 31785) >> 15;   /* 1.5x into a soft clip, 0.97 */
            out[2u * j] += s;
            out[2u * j + 1u] += s;
        }
        ly1 = clampi(ly1, -98304, 98304); ly2 = clampi(ly2, -98304, 98304);
        ly3 = clampi(ly3, -98304, 98304); ly4 = clampi(ly4, -98304, 98304);
        if (env_vco < 4096) env_vco = 0;
        if (env_vcf < 4096) env_vcf = 0;
    }
    seq_now += n;
    fx_mod();
    snd_on = fx_audio(out, n, snd_on);          /* (the echoes count as sound: no flash write under them) */
    if (sc_st == 1u || sc_st == 2u) scope(out, n);
}

/* ================================================================ notes in (main loop) */
static uint32_t kbd_note = 255;
static void note_in(uint32_t on, uint32_t note, uint32_t vel)
{
    if (on) {
        if (note >= 36u && note <= 43u) { push(T_STEP, note - 36u, vel, 0); return; }
        kbd_note = note;
        kbd_tr = clampi((int32_t)note - 60, -48, 48);
        push(T_NOTE, 0, vel, kbd_tr);
    } else if (note == kbd_note) {
        kbd_note = 255;
        kbd_tr = 0;
    }
}

#include "kit_mirror.h"
#define BACKUP_STOP() (all_off(), clock_stop())
#define BACKUP_TAG0 'D'                        /* the backup page tells firmwares apart by this: DF */
#define BACKUP_TAG1 'F'
#include "kit_backup.h"

/* ================================================================ settings and kits */
static void kit_check(kit_t *k)
{
    uint32_t i;
    k->ver = KIT_VER;
    for (i = 0; i < NP; i++) k->p[i] = (uint8_t)clampi(k->p[i], PM[i].lo, PM[i].hi);
    for (i = 0; i < 8u; i++) { k->pitch[i] = (int8_t)clampi(k->pitch[i], -24, 24); k->vel[i] &= 127u; }
    for (i = 0; i < NCAB; i++) {
        cable_t *c = &k->cab[i];
        if (c->src > NSRC || c->dst > NDST) c->src = c->dst = 0;
        c->amt = (int8_t)clampi(c->amt, -64, 63);
    }
    for (i = 0; i < NFX; i++) fx_put(k, i, (int32_t)fx_get(k, i));
}
static void ext_check(kext_t *x)
{
    uint32_t i;
    x->ver = EXT_VER;
    if (x->swing > SWING_MAX) x->swing = 0;
    for (i = 0; i < 8u; i++) x->st[i] &= 31u;
}
static uint32_t dirty, t_change;                /* the working state is to be saved, and since when */
/* the saved kits: 64 in the 8 blobs, blob i keeps i, i + 8, i + 16 .. (ver 0: not saved, the factory kit). A shorter blob
 * is an older firmware's (0.2: kit i alone, the test builds before 0.3: 24 kits): still read, and rewritten in the new
 * form by the next save */
static kit_t bank[NKIT / NBLOB];
static kext_t xbank[NKIT / NBLOB];              /* their steps' extras, behind them in the same sector */
_Static_assert(NKIT % NBLOB == 0u, "whole banks");
static void bank_load(uint32_t b)
{
    static const uint8_t KITS_IN[3] = {NKIT / NBLOB, 3, 1};
    uint32_t i;
    if (blob_tail_load(b, xbank, sizeof xbank)) memset(xbank, 0, sizeof xbank);
    for (i = 0; i < 3u; i++) {
        memset(bank, 0, sizeof bank);
        if (!blob_load(b, bank, KITS_IN[i] * sizeof bank[0])) return;
    }
    memset(bank, 0, sizeof bank);
}
static int kit_save(uint32_t slot, const kit_t *k, const kext_t *x)
{
    int rc;
    bank_load(slot % NBLOB);
    bank[slot / NBLOB] = *k;
    xbank[slot / NBLOB] = *x;
    rc = blob_save(slot % NBLOB, bank, sizeof bank);
    return rc ? rc : blob_tail_save(slot % NBLOB, xbank, sizeof xbank);
}
static void kit_read(uint32_t slot, kit_t *k, kext_t *x)   /* a saved kit, else the factory one */
{
    uint32_t saved;
    bank_load(slot % NBLOB);
    saved = bank[slot / NBLOB].ver == KIT_VER;
    *k = saved ? bank[slot / NBLOB] : KIT0[slot];
    if (saved) *x = xbank[slot / NBLOB]; else memset(x, 0, sizeof *x);
    kit_check(k);
    ext_check(x);
}
static void voice_set(const kit_t *kit, const kext_t *x)   /* a kit to what the ISR reads (the ISR itself, or with it held off) */
{
    uint32_t i;
    for (i = 0; i < NP; i++) vp[i] = kit->p[i];
    for (i = 0; i < 8u; i++) { vpitch[i] = kit->pitch[i]; vvel[i] = kit->vel[i]; vst[i] = x->st[i]; }
    vswing = x->swing;
    for (i = 0; i < NFX; i++) vfx[i] = (uint8_t)fx_get(kit, i);
    for (i = 0; i < NCAB; i++) {
        const cable_t *c = &kit->cab[i];
        vcab_s[i] = c->dst ? c->src : 0u;
        vcab_d[i] = c->dst;
        vcab_a[i] = c->amt;
    }
}
static void publish(void)                       /* the kit to the ISR, whole: the chain may bring the next one at any time */
{
    fm1_irq_off();
    if (!ch_taken) voice_set(&set.kit, &seq.ext);
    fm1_irq_on();
}
#include "pochwerk_chain.h"                         /* the chain's main-loop side, the Euclid generator */
static void kit_load(uint32_t slot)
{
    slot %= NKIT;
    chain_take();
    kit_leave();
    kit_enter(slot);
}
static void set_load(void)
{
    if (settings_load(&set, sizeof set) || set.ver != SET_VER) {
        set.ver = SET_VER; set.oct = 0; set.ch = 0; set.sync_int = 0; set.tempo = 120; set.flags = 0;
        memset(&seq, 0, sizeof seq);
        set.slot = 0;
        kit_enter(0);
    } else if (settings_tail_load(&seq, sizeof seq) || seq.ver != SEQ_VER) memset(&seq, 0, sizeof seq);
    if ((int8_t)set.oct < -2 || (int8_t)set.oct > 2) set.oct = 0;
    if (set.ch > 16u) set.ch = 0;
    if (set.tempo < 40u || set.tempo > 240u) set.tempo = 120;
    set.sync_int &= 1u; set.slot %= NKIT; set.edited &= 1u; set.flags &= F_SPK_OFF;
    kit_check(&set.kit);
    ext_check(&seq.ext);
    chain_check();
}
static void set_save(void) { seq.ver = SEQ_VER; settings_save(&set, sizeof set); settings_tail_save(&seq, sizeof seq); }

/* the morph: the kit on its way to another one, mo_pos 0 .. 127. Numbers slide, switches flip half way, the steps' pitch
 * one step after the other; a cable that both have slides, another one fades out by the middle and the new one in. Any
 * other change of the kit is where the next move starts from: mo_pos is 0 again */
static kit_t mo_a, mo_b, mo_last;
static kext_t mo_ax, mo_bx, mo_lastx;           /* (the steps' extras: flip half way) */
static uint32_t mo_to = 1, mo_pos;
static int32_t mo_mix(int32_t a, int32_t b, int32_t t) { int32_t d = (b - a) * t; return a + (d + (d < 0 ? -63 : 63)) / 127; }
static void morph_check(void)
{
    const uint8_t *a = (const uint8_t *)&set.kit, *b = (const uint8_t *)&mo_last;
    uint32_t i;
    if (mo_pos && memcmp(&seq.ext, &mo_lastx, sizeof mo_lastx)) mo_pos = 0;
    if (mo_pos) for (i = 0; i < sizeof mo_last; i++) if (a[i] != b[i]) { mo_pos = 0; break; }
}
static void morph(uint32_t to, uint32_t pos)
{
    int32_t t = (int32_t)pos;
    uint32_t i, late = pos >= 64u;
    kit_t k;
    morph_check();
    if (!mo_pos) { mo_a = set.kit; mo_ax = seq.ext; }
    if (!mo_pos || to != mo_to) {
        uint32_t ed, want;
        kit_get(to, &mo_b, &mo_bx, &ed, &want);
    }
    mo_to = to;
    if (!pos && !mo_pos) return;
    k = pos == 127u ? mo_b : mo_a;
    for (i = 0; i < NP; i++) k.p[i] = PM[i].kind == K_SW || i == P_LEN ? (late ? mo_b : mo_a).p[i] : (uint8_t)mo_mix(mo_a.p[i], mo_b.p[i], t);
    for (i = 0; i < 8u; i++) {
        k.pitch[i] = pos * 9u >= (i + 1u) * 127u ? mo_b.pitch[i] : mo_a.pitch[i];
        k.vel[i] = (uint8_t)mo_mix(mo_a.vel[i], mo_b.vel[i], t);
    }
    for (i = 0; i < NCAB; i++) {
        const cable_t *a = &mo_a.cab[i], *b = &mo_b.cab[i], *c = late ? b : a;
        k.cab[i].src = c->src; k.cab[i].dst = c->dst;
        k.cab[i].amt = (int8_t)(a->src == b->src && a->dst == b->dst ? mo_mix(a->amt, b->amt, t) : late ? c->amt * (t - 63) / 64 : c->amt * (64 - t) / 64);
    }
    for (i = 0; i < NFX; i++) fx_put(&k, i, i == X_TIME || i == X_PING ? (int32_t)fx_get(late ? &mo_b : &mo_a, i) : mo_mix((int32_t)fx_get(&mo_a, i), (int32_t)fx_get(&mo_b, i), t));
    set.kit = mo_last = k;
    seq.ext = mo_lastx = late ? mo_bx : mo_ax;
    mo_pos = pos;
    set.edited = 1; dirty = 1; t_change = fm1_ms;
}

/* ================================================================ the screen */
#define C_ACC RGB(255, 125, 0)                  /* amber */
#define C_DARK RGB(150, 80, 10)
#define C_TXT RGB(255, 255, 255)
#define C_OFF RGB(170, 170, 170)
#define C_BG RGB(44, 44, 44)
enum { PG_VCO1, PG_VCO2, PG_MIX, PG_VCF, PG_VCA, PG_SEQ, PG_GLOBAL, PG_PATCH, PG_DELAY, PG_CHORUS, PG_REVERB, PG_DRIVE, PG_MORPH, PG_GROOVE, PG_CHAIN, NPAGE };
static const char *const PAGE_NAME[NPAGE] = {"VCO 1", "VCO 2", "MIXER", "VCF", "VCA", "SEQUENCER", "GLOBAL", "PATCHBAY", "DELAY", "CHORUS", "REVERB", "DRIVE", "MORPH", "GROOVE", "CHAIN"};
static const uint8_t PAGE_SEL[5] = {P_VCO1_WAVE, P_VCO2_WAVE, 255, P_VCF_MODE, P_VCA_ATK};
static const uint8_t PAGE_BTN[NPAGE] = {BTN_EDIT, BTN_LFO, BTN_FX, BTN_ENV, BTN_ARP, BTN_SEQ, BTN_GLO, BTN_HOME, BTN_FX, BTN_FX, BTN_FX, BTN_FX, BTN_HOME, BTN_SEQ, BTN_SEQ};
/* the effect pages' knobs: DELAY 1..4, CHORUS 1..3, REVERB 1..3, DRIVE 1 */
static const char *const FX_NAME[NFX] = {"TIME", "FEEDBACK", "TONE", "MIX", "RATE", "DEPTH", "MIX", 0, "SIZE", "DAMPING", "MIX", "DRIVE"};
static uint32_t fx_knob(uint32_t pg, uint32_t k)   /* the setting under knob k, NFX: none */
{
    if (pg == PG_DELAY) return k;
    if (pg == PG_DRIVE) return k ? (uint32_t)NFX : (uint32_t)X_DRIVE;
    return k > 2u ? (uint32_t)NFX : (pg == PG_CHORUS ? X_RATE : X_SIZE) + k;
}
static const char *const L_TIME[8] = {"1/32", "1/16T", "1/16", "1/8T", "1/16.", "1/8", "1/8.", "1/4"};
static const char *const NOTE_NAME[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

static char *put(char *p, const char *a) { while (*a) *p++ = *a++; *p = 0; return p; }
static char *put_u(char *p, uint32_t v)
{
    char b[10];
    uint32_t n = 0;
    do { b[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n) *p++ = b[--n];
    *p = 0;
    return p;
}
static char *put_i(char *p, int32_t v)
{
    if (v > 0) *p++ = '+';
    else if (v < 0) { *p++ = '-'; v = -v; }
    return put_u(p, (uint32_t)v);
}
static char *put_time(char *p, uint32_t k)      /* the decay knob as time: 3 ms * 2000^(k/127) */
{
    static const uint16_t MS_PER_8[17] = {3, 5, 8, 13, 20, 32, 50, 80, 125, 200, 315, 500, 790, 1250, 1980, 3150, 6000};
    uint32_t ms = MS_PER_8[k >> 3], nx = MS_PER_8[(k >> 3) + 1u > 16u ? 16u : (k >> 3) + 1u];
    ms += (nx - ms) * (k & 7u) / 8u;
    if (ms < 1000u) return put(put_u(p, ms), " MS");
    p = put_u(p, ms / 1000u); *p++ = '.'; *p++ = (char)('0' + ms / 100u % 10u);
    return put(p, " S");
}
static void value_text(char *s, uint32_t pi, uint32_t v)
{
    switch (PM[pi].kind) {
    case K_BIP: put_i(s, (int32_t)v - 64); break;
    case K_NOTE: s = put(s, NOTE_NAME[v % 12u]); if (v < 12u) put(s, "-1"); else put_u(s, v / 12u - 1u); break;   /* C4 = 60 */
    case K_TIME: put_time(s, v); break;
    case K_SW: put(s, PM[pi].lab[v]); break;
    default: put_u(s, v);
    }
}

/* the screen, 240 x 240 on 1.54 inches: big letters, one thing a line. The page and the kit (24 px), the four knobs top to
 * bottom (32 px), a line for the switch, the messages and the kit's name (24 px), the 8 steps as a strip */
#define ROW_Y 28u
#define FOOT_Y 206u
static const char *const ROW_NAME[20] = {       /* PM's names as they fit in front of a value: the page says the rest */
    "DECAY", "EG AMT", "FREQ", "1>2 FM",   "PMOD", "EG AMT", "FREQ", "SYNC",
    "VCO 1", "NOISE", "VCO 2", "NOISE>VCF", "CUTOFF", "RESO", "EG AMT", "DECAY",   "DECAY", "VOLUME", "ATTACK", "CLK DIV"};
typedef struct { const char *label; char value[20]; int32_t bar, lo, hi; uint32_t bip; } row_t;
static void draw_row(uint32_t y, uint32_t h, const row_t *w)   /* one knob: its name, the value, a bar if there is room */
{
    int32_t x0 = 2, span = 236, mid, xv;
    cv_begin(240, h, C_BLACK);
    cv_text(2, 0, &FONT_B, w->label, C_TXT);
    cv_text(238 - text_w(&FONT_B, w->value), 0, &FONT_B, w->value, C_ACC);
    if (h >= 40u && w->hi > w->lo) {
        cv_rect(x0, 33, span, 6, C_BG);
        xv = x0 + (w->bar - w->lo) * span / (w->hi - w->lo);
        if (w->bip) {
            mid = x0 + span / 2;
            if (xv >= mid) cv_rect(mid, 33, xv - mid + 1, 6, C_ACC);
            else cv_rect(xv, 33, mid - xv, 6, C_ACC);
            cv_rect(mid - 1, 32, 3, 8, C_TXT);
        } else cv_rect(x0, 33, xv - x0 + 1, 6, C_ACC);
    }
    cv_blit(0, y);
}

static void draw_foot(const char *t, uint16_t col)   /* the line under the knobs */
{
    draw_text_box(0, FOOT_Y, 240, &FONT_M, t, col, 1);
}

static void draw_steps(uint32_t play, uint32_t edit, uint32_t len)   /* the SEQ page: the 8 steps */
{
    uint32_t s, r;
    cv_begin(240, 48, C_BLACK);
    for (s = 0; s < 8u; s++) {
        int32_t x = 1 + (int32_t)s * 30, h = set.kit.vel[s] * 42 / 127, py = 23 - set.kit.pitch[s] * 20 / 24;
        uint16_t bg = s >= len ? C_BLACK : s == play ? RGB(90, 50, 0) : C_BG;
        cv_rect(x, 0, 28, 48, bg);
        if (h) cv_rect(x + 7, 45 - h, 14, h, s >= len ? RGB(70, 70, 70) : s == play ? C_ACC : C_DARK);
        if (h > 4 && ST_CH(seq.ext.st[s])) cv_rect(x + 10, 47 - h, 8, h - 4, bg);   /* CHANCE: hollow; RATCHET: cut in so many pieces */
        for (r = ST_RT(seq.ext.st[s]); r; r--) cv_rect(x + 7, 44 - h * (int32_t)r / (int32_t)(ST_RT(seq.ext.st[s]) + 1u), 14, 2, bg);
        cv_rect(x + 3, py - 1, 22, 4, s >= len ? RGB(110, 110, 110) : C_TXT);
        if (s == edit) { cv_rect(x, 0, 28, 2, C_ACC); cv_rect(x, 46, 28, 2, C_ACC); cv_rect(x, 0, 2, 48, C_ACC); cv_rect(x + 26, 0, 2, 48, C_ACC); }
    }
    cv_blit(0, 157);
}
static void draw_strip(uint32_t play, uint32_t len)   /* the other pages: where the sequence is, which steps play */
{
    uint32_t s;
    cv_begin(240, 7, C_BLACK);
    for (s = 0; s < len; s++)
        cv_rect(1 + (int32_t)s * 30, 0, 28, 7, s == play ? C_ACC : set.kit.vel[s] ? RGB(120, 120, 120) : C_BG);
    cv_blit(0, 233);
}

/* ================================================================ the main loop */
/* the patchbay: the OUT jacks above, the IN jacks below, the cables between; the list of the 8 cables under it */
static int32_t jack_x(uint32_t in, uint32_t j) { return in ? 7 + (int32_t)j * 119 / 10 : 14 + (int32_t)j * 26; }
static void draw_jack(int32_t x, int32_t y, uint16_t ring, uint16_t hole)
{
    int32_t dx, dy;
    for (dy = -5; dy <= 5; dy++)
        for (dx = -5; dx <= 5; dx++) {
            int32_t d = dx * dx + dy * dy;
            if (d <= 26) cv_pset(x + dx, y + dy, d >= 10 ? ring : hole);
        }
}
static void draw_cable(int32_t x0, int32_t x1, uint16_t col)   /* a sagging curve from an OUT jack to an IN jack */
{
    int32_t t, px = x0, py = 10, xm = (x0 + x1) / 2;
    for (t = 1; t <= 16; t++) {                 /* a quadratic Bezier, the control point below the middle */
        int32_t a = 16 - t, b = t;
        int32_t x = (a * a * x0 + 2 * a * b * xm + b * b * x1) / 256;
        int32_t y = (a * a * 10 + 2 * a * b * 66 + b * b * 54) / 256;
        cv_line(px, py, x, y, col);
        cv_line(px + 1, py, x + 1, y, col);
        px = x; py = y;
    }
}
static void draw_patch(uint32_t sel)
{
    uint32_t i, j, used_in = 0, used_out = 0;
    cv_begin(240, 64, C_BLACK);
    for (i = 0; i < NCAB; i++) {
        const cable_t *c = &set.kit.cab[i];
        if (c->src && c->dst) { used_out |= 1u << (c->src - 1u); used_in |= 1u << (c->dst - 1u); }
    }
    for (j = 0; j < NSRC; j++)                  /* the edited cable's jacks ringed white */
        draw_jack(jack_x(0, j), 10, set.kit.cab[sel].src == j + 1u ? C_WHITE : C_ACC, used_out >> j & 1u ? C_DARK : RGB(10, 10, 10));
    for (j = 0; j < NDST; j++)
        draw_jack(jack_x(1, j), 54, set.kit.cab[sel].dst == j + 1u ? C_WHITE : C_OFF, used_in >> j & 1u ? C_DARK : RGB(10, 10, 10));
    for (i = 0; i <= NCAB; i++) {               /* the others first, the one being edited on top */
        uint32_t ci = i < NCAB ? i : sel;
        const cable_t *c = &set.kit.cab[ci];
        if ((i < NCAB && ci == sel) || !c->src || !c->dst) continue;
        draw_cable(jack_x(0, c->src - 1u), jack_x(1, c->dst - 1u), i == NCAB ? C_ACC : RGB(130, 130, 130));
    }
    cv_blit(0, ROW_Y);
    {                                           /* the cable being edited, big; the others are in the drawing */
        const cable_t *c = &set.kit.cab[sel];
        char t[20], *p;
        cv_begin(240, 32, C_BLACK);
        p = put_u(t, sel + 1u); *p = 0;
        cv_text(2, 0, &FONT_B, t, C_OFF);
        cv_text(238 - 12 * 16, 0, &FONT_B, c->src ? SRC_NAME[c->src - 1u] : "K1 = OUT", c->src ? C_ACC : C_OFF);
        cv_blit(0, 98);
        cv_begin(240, 32, C_BLACK);
        cv_text(2, 0, &FONT_B, ">", C_OFF);
        cv_text(238 - 12 * 16, 0, &FONT_B, c->dst ? DST_NAME[c->dst - 1u] : "K2 = IN", c->dst ? C_TXT : C_OFF);
        cv_blit(0, 132);
        {
            row_t w = {"AMOUNT", "", c->amt, -64, 63, 1};
            put_i(w.value, c->amt);
            draw_row(164, 40, &w);
        }
    }
}

static uint32_t idle_ok;
static void app_idle(void) { if (idle_ok) midi_poll(1); }

static int32_t accel(int32_t e) { int32_t a = e < 0 ? -e : e; return a >= 4 ? e * 4 : a >= 2 ? e * 2 : e; }

/* the main loop: app_init once, then app_pass over and over (the browser emulator, web/, calls the two itself) */
static uint32_t prev, page = PG_VCO1, edit, msg_t, cab_sel, page_drawn = ~0u, sig_patch = ~0u;
static uint32_t ch_sel, sig_row[4] = {~0u, ~0u, ~0u, ~0u}, sig_steps = ~0u, sig_stat = ~0u, sig_head = ~0u;
static const char *msg;
static const char *const OCT_MSG[5] = {"OCTAVE -2", "OCTAVE -1", "OCTAVE 0", "OCTAVE +1", "OCTAVE +2"};
static uint8_t held[27];
/* GLOBAL, SEL: the line below shows how the audio does instead of the transport, twice a second: the longest render in % of
 * the time there is, then the gaps since SEL: USB (the computer got too little), DAC (the speaker) */
static uint32_t meter, meter_t, meter_pc, meter_usb0, meter_dac0;
static void meter_toggle(void)
{
    meter ^= 1u;
    meter_usb0 = audio_usb_gaps(); meter_dac0 = audio_dac_gaps();
    audio_load(0);
    meter_pc = 0; meter_t = fm1_ms;
}
static uint32_t meter_n(uint32_t v) { return v > 99u ? 99u : v; }
static char *put_meter(char *p)
{
    p = put_u(p, meter_pc); p = put(p, "% USB "); p = put_u(p, meter_n(audio_usb_gaps() - meter_usb0));
    p = put(p, " DAC "); return put_u(p, meter_n(audio_dac_gaps() - meter_dac0));
}
#include "pochwerk_splash.h"
#include "kit_splash.h"                            /* the logo at power-on */
#include "pochwerk_edit.h"                          /* the editor page over USB, the MIDI CCs */

static void app_init(void)
{
    set_load();
    publish();
    midi_ch = set.ch;
    clk_tempo = set.tempo;
    clock_set_sync(set.sync_int);
    out_off = set.flags & F_SPK_OFF;
    splash_start();
}

static void app_pass(void)
{
    {
        uint32_t keys, down, up, b, rel, chg = 0, s, sig, k;
        int32_t e, oct = (int8_t)set.oct;
        edit_poll();
        if (mirror_poll()) { lcd_fill(0, 0, 240, 240, C_BLACK); sig_row[0] = sig_row[1] = sig_row[2] = sig_row[3] = sig_steps = sig_stat = sig_head = sig_patch = ~0u; }
        if (backup_poll()) { platform_poll(); return; }
        platform_poll();
        clock_poll();
        chain_poll();

        /* ---- the keys */
        keys = fm1_in.notes;
        down = keys & ~prev; up = prev & ~keys; prev = keys;
        for (k = 0; k < 27u; k++) {
            static const int8_t STEP_OF[13] = {0, -1, 1, -2, 2, -3, 3, 4, -4, 5, -5, 6, 7};   /* F3..F4: -n = a function */
            if (k < 13u) {
                int32_t f = STEP_OF[k];
                if (!(down >> k & 1u)) continue;
                if (f >= 0) { edit = (uint32_t)f; if (!clk_run) push(T_STEP, edit, 127, 0); }
                else if (f == -1) push(T_CUR, 0, 0, 0);
                else if (f == -2) push(T_ADV, 0, 0, 0);
                else if (f == -3) push(T_RESET, 0, 0, 0);
                else {                          /* random pitches / velocities */
                    static uint32_t ui_rnd = 0x9E3779B9u;
                    uint32_t r;
                    for (s = 0; s < 8u; s++) {
                        ui_rnd = ui_rnd * 1664525u + 1013904223u; r = ui_rnd >> 8;
                        if (f == -4) set.kit.pitch[s] = (int8_t)((int32_t)(r % 25u) - 12);
                        else set.kit.vel[s] = (uint8_t)(r % 4u == 0u ? 0u : 40u + r % 88u);
                    }
                    chg = 1;
                }
            } else {                            /* F#4..G5: chromatic, C5 (key 19) = 60 at OCT 0 */
                if (down >> k & 1u) { held[k] = (uint8_t)clampi(41 + (int32_t)k + 12 * oct, 0, 127); key_note(1, held[k], 110); }
                if (up >> k & 1u) key_note(0, held[k], 0);
            }
        }

#if BOARD_SMK37
        {                                       /* the SMK-37's pads: 1..8 play steps 1..8 with their velocity, 9..16 the same */
            int32_t pe;
            smk_pad_events = 1;
            while ((pe = smk_pad_take()) >= 0)
                if (pe & 0x7F) { edit = ((uint32_t)pe >> 8) & 7u; push(T_STEP, edit, (uint32_t)pe & 0x7Fu, 0); }
        }
#endif
        /* ---- the buttons */
        b = fm1_input_edges(&rel);
        for (k = 0; k < NPAGE; k++)
            if (k < PG_DELAY && b & (1u << PAGE_BTN[k])) {   /* (FX again: DELAY, CHORUS, REVERB, DRIVE, back; HOME again: MORPH; SEQ again: GROOVE, CHAIN, back) */
                if (k == PG_MIX) page = page == PG_MIX ? PG_DELAY : page >= PG_DELAY && page < PG_DRIVE ? page + 1u : PG_MIX;
                else if (k == PG_SEQ) page = page == PG_SEQ ? PG_GROOVE : page == PG_GROOVE ? PG_CHAIN : PG_SEQ;
                else page = page != k ? k : k == PG_GLOBAL ? PG_VCO1 : k == PG_PATCH ? PG_MORPH : k;
                break;
            }
        if (b & (1u << BTN_PLAY)) clock_toggle();
        if (b & (1u << BTN_REC)) {
            if (page == PG_GLOBAL) { clock_tap(); set.tempo = (uint8_t)clk_tempo; dirty = 1; t_change = fm1_ms; }
            else push(T_ADV, 0, 0, 0);
        }
        if (b & (1u << BTN_OCT_DOWN) && oct > -2) { set.oct = (uint8_t)(oct - 1); msg = OCT_MSG[oct + 1]; msg_t = fm1_ms; dirty = 1; t_change = fm1_ms; }
        if (b & (1u << BTN_OCT_UP) && oct < 2) { set.oct = (uint8_t)(oct + 1); msg = OCT_MSG[oct + 3]; msg_t = fm1_ms; dirty = 1; t_change = fm1_ms; }
        if (b & (1u << BTN_SEL) && page < 5u && PAGE_SEL[page] != 255u) { set.kit.p[PAGE_SEL[page]] ^= 1u; chg = 1; }
        if (b & (1u << BTN_SEL) && page == PG_GLOBAL) meter_toggle();
        if (b & (1u << BTN_SEL) && page == PG_DELAY) { fx_put(&set.kit, X_PING, !fx_get(&set.kit, X_PING)); chg = 1; }
        if (b & (1u << BTN_SEL) && page == PG_GROOVE) { seq_rotate(1); chg = 1; }
        if (b & (1u << BTN_SEL) && page == PG_CHAIN && ch_sel < seq.n) { chain_set(ch_sel, 0, 0); dirty = 1; t_change = fm1_ms; }
        if (b & (1u << BTN_SEL) && page == PG_PATCH) { set.kit.cab[cab_sel].src = set.kit.cab[cab_sel].dst = 0; chg = 1; }   /* pulled */
        if (b & (1u << BTN_SAVE)) { save_req = 1; save_fail = 0; msg = clk_run ? "SAVES WHEN STOPPED" : 0; msg_t = fm1_ms; }

        /* ---- the encoders */
        if ((e = fm1_enc_take(ENC_ALGORITHM)) != 0) page = (uint32_t)clampi((int32_t)page + e, 0, NPAGE - 1);
        if ((e = fm1_enc_take(ENC_SELECT)) != 0) {
            if (page == PG_PATCH) cab_sel = (uint32_t)clampi((int32_t)cab_sel + e, 0, NCAB - 1);
            else if (page == PG_CHAIN) ch_sel = (uint32_t)clampi((int32_t)ch_sel + e, 0, NCHAIN - 1);
            else edit = (uint32_t)clampi((int32_t)edit + e, 0, 7);
        }
        if ((e = fm1_enc_take(ENC_PRESETS)) != 0) {
            int32_t sl = clampi((int32_t)set.slot + accel(e), 0, NKIT - 1);
            if ((uint32_t)sl != set.slot) { kit_load((uint32_t)sl); publish(); dirty = 1; t_change = fm1_ms; msg = KIT_NAME[sl]; msg_t = fm1_ms; }
        }
        for (k = 0; k < 4u; k++) {
            if ((e = fm1_enc_take(ENC_KNOB1 + k)) == 0) continue;
            if (page < 5u) {
                uint32_t pi = (uint32_t)page * 4u + k;
                int32_t step = PM[pi].kind == K_SW ? (e > 0 ? 1 : -1) : accel(e);
                set.kit.p[pi] = (uint8_t)clampi((int32_t)set.kit.p[pi] + step, PM[pi].lo, PM[pi].hi);
                chg = 1;
            } else if (page == PG_SEQ) {
                if (k == 0u) { clk_tempo = set.tempo = (uint8_t)clampi((int32_t)set.tempo + accel(e), 40, 240); dirty = 1; t_change = fm1_ms; }
                if (k == 1u) set.kit.pitch[edit] = (int8_t)clampi(set.kit.pitch[edit] + e, -24, 24);
                if (k == 2u) set.kit.vel[edit] = (uint8_t)clampi(set.kit.vel[edit] + accel(e), 0, 127);
                if (k == 3u) set.kit.p[P_LEN] = (uint8_t)clampi(set.kit.p[P_LEN] + e, 1, 8);
                if (k) chg = 1;
            } else if (page == PG_PATCH) {
                cable_t *c = &set.kit.cab[cab_sel];
                uint32_t was = c->src && c->dst;
                if (k == 0u) c->src = (uint8_t)clampi((int32_t)c->src + e, 0, NSRC);
                if (k == 1u) c->dst = (uint8_t)clampi((int32_t)c->dst + e, 0, NDST);
                if (k == 2u) c->amt = (int8_t)clampi(c->amt + accel(e), -64, 63);
                if (k == 3u) { cab_sel = (uint32_t)clampi((int32_t)cab_sel + e, 0, NCAB - 1); continue; }
                if (!was && c->src && c->dst && !c->amt) c->amt = 32;   /* a new cable: half open */
                chg = 1;
            } else if (page == PG_GROOVE) {
                uint8_t *st = &seq.ext.st[edit];
                if (k == 0u) seq.ext.swing = (uint8_t)clampi((int32_t)seq.ext.swing + e, 0, SWING_MAX);
                if (k == 1u) *st = (uint8_t)((*st & ~7u) | (uint32_t)clampi((int32_t)ST_CH(*st) - e, 0, 7));   /* (to the right: more often) */
                if (k == 2u) *st = (uint8_t)((*st & 7u) | (uint32_t)clampi((int32_t)ST_RT(*st) + e, 0, 3) << 3);
                if (k == 3u) seq_euclid((uint32_t)clampi((int32_t)seq_count() + (e > 0 ? 1 : -1), 0, 8));
                chg = 1;
            } else if (page == PG_CHAIN) {
                chent_t c = ch_sel < seq.n ? seq.e[ch_sel] : (chent_t){0, 1};
                if (k == 0u) { ch_sel = (uint32_t)clampi((int32_t)ch_sel + e, 0, (int32_t)(seq.n < NCHAIN ? seq.n : NCHAIN - 1u)); continue; }
                if (k == 3u) chain_on(e > 0);
                else if (ch_sel >= seq.n) { if (k == 1u) chain_set(ch_sel, set.slot + 1u, 1); }   /* a new entry: the kit that plays */
                else if (k == 1u) chain_set(ch_sel, (uint32_t)clampi((int32_t)c.kit + accel(e), 0, NKIT - 1) + 1u, c.reps);
                else chain_set(ch_sel, c.kit + 1u, (uint32_t)clampi((int32_t)c.reps + e, 1, REPS_MAX));
                dirty = 1; t_change = fm1_ms;
            } else if (page == PG_MORPH) {
                if (k == 0u) morph((uint32_t)clampi((int32_t)mo_to + accel(e), 0, NKIT - 1), mo_pos);
                if (k == 1u) morph(mo_to, (uint32_t)clampi((int32_t)mo_pos + accel(e), 0, 127));
            } else if (page >= PG_DELAY && page < PG_MORPH) {
                uint32_t fi = fx_knob(page, k);
                if (fi >= NFX) continue;
                fx_put(&set.kit, fi, (int32_t)fx_get(&set.kit, fi) + (fi == X_TIME || fi == X_DRIVE ? (e > 0 ? 1 : -1) : accel(e)));
                chg = 1;
            } else {                            /* GLOBAL */
                if (k == 0u) set.ch = (uint8_t)clampi((int32_t)set.ch + e, 0, 16);
                if (k == 1u) { set.sync_int = e > 0; clock_set_sync(set.sync_int); }
                if (k == 2u) clk_tempo = set.tempo = (uint8_t)clampi((int32_t)set.tempo + accel(e), 40, 240);
                if (k == 3u) set.flags = (uint8_t)(e > 0 ? set.flags & ~F_SPK_OFF : set.flags | F_SPK_OFF);
                dirty = 1; t_change = fm1_ms;
            }
        }
        if (ch_sel > seq.n) ch_sel = seq.n;
        if (ch_sel >= NCHAIN) ch_sel = NCHAIN - 1u;
        if (chg) { set.edited = 1; dirty = 1; t_change = fm1_ms; }
        morph_check();
        publish();
        midi_ch = set.ch;
        out_off = set.flags & F_SPK_OFF;
        midi_poll(0);

        /* ---- save: the working state 2 s after a change, a slot on SAVE; only when stopped and silent (an erase
         *      stalls the sound) */
        fx_hush = (save_req || stash_want()) && !clk_run;         /* (SAVE does not wait for a minute of echoes) */
        if (!clk_run && !snd_on) {
            if (save_req) {
                kit_check(&set.kit);
                save_fail = kit_save(set.slot, &set.kit, &seq.ext) != 0;
                msg = save_fail ? "NOT SAVED" : "SAVED";
                msg_t = fm1_ms;
                set.edited = 0; save_req = 0; dirty = 1; t_change = fm1_ms - 2001u;
                chain_changed();
            } else if (stash_want()) stash_save();
            if (dirty && fm1_ms - t_change > 2000u) { set_save(); dirty = 0; }
        }

        /* ---- the LEDs */
        {
            static const uint8_t STEP_KEY[8] = {0, 2, 4, 6, 7, 9, 11, 12};
            static uint32_t beat_seen, beat_t;
            uint32_t lit = clk_run ? seq_pos % 8u : edit;
            for (k = 0; k < 8u; k++) fm1_led_key(KEY_LED(STEP_KEY[k]), k == lit);
            for (k = 0; k < NPAGE; k++) if (k < PG_DELAY) fm1_led_key(PAGE_BTN[k], PAGE_BTN[k] == PAGE_BTN[page]);
            fm1_led_key(BTN_OCT_DOWN, oct < 0);
            fm1_led_key(BTN_OCT_UP, oct > 0);
            if (clk_ui_beat != beat_seen) { beat_seen = clk_ui_beat; beat_t = fm1_ms; }
            fm1_led_key(BTN_PLAY, clk_run && fm1_ms - beat_t > 90u);
        }

        /* ---- the screen: what changed */
        if (splash_poll(keys || b || chg || msg)) return;
        idle_ok = 1;
        if (page != page_drawn) {               /* another page: every line anew (a knob's line may be another height) */
            if (page_drawn == ~0u || page == PG_PATCH || page_drawn == PG_PATCH || page == PG_SEQ || page_drawn == PG_SEQ)
                lcd_fill(0, ROW_Y, 240, 240u - ROW_Y, C_BLACK);
            sig_row[0] = sig_row[1] = sig_row[2] = sig_row[3] = sig_steps = sig_stat = sig_patch = ~0u;
        }
        page_drawn = page;
        if (page == PG_PATCH) {
            uint32_t h = cab_sel;
            for (k = 0; k < NCAB; k++)
                h = h * 131u + set.kit.cab[k].src * 7u + set.kit.cab[k].dst * 37u + (uint8_t)set.kit.cab[k].amt * 1031u;
            if (h != sig_patch) { sig_patch = h; draw_patch(cab_sel); }
        }
        sig = page | (uint32_t)set.slot << 4 | (uint32_t)set.edited << 10;
        if (sig != sig_head) {
            char h[24], *p;
            sig_head = sig;
            draw_text_box(0, 1, 140, &FONT_M, PAGE_NAME[page], C_ACC, 0);
            p = put(h, "KIT "); p = put_u(p, set.slot + 1u);
            if (set.edited) put(p, "*");
            draw_text_box(140, 1, 100, &FONT_M, h, C_TXT, 2);
        }
        for (k = 0; k < 4u && page != PG_PATCH; k++) {
            row_t w = {"", "", 0, 0, 0, 0};
            if (page < 5u) {
                uint32_t pi = page * 4u + k, v = set.kit.p[pi];
                w.label = ROW_NAME[pi]; value_text(w.value, pi, v);
                w.bar = (int32_t)v; w.lo = PM[pi].lo; w.hi = PM[pi].hi; w.bip = PM[pi].kind == K_BIP;
                sig = page << 16 | pi << 8 | v;
            } else if (page == PG_SEQ) {
                static const char *const SL[4] = {"TEMPO", "PITCH", "VELO", "LENGTH"};
                char *p;
                w.label = SL[k];
                if (k == 0u) { put_u(w.value, set.tempo); sig = set.tempo; }
                if (k == 1u) { p = put(w.value, "S"); p = put_u(p, edit + 1u); p = put(p, " "); put_i(p, set.kit.pitch[edit]); sig = edit << 8 | (uint8_t)set.kit.pitch[edit]; }
                if (k == 2u) { p = put(w.value, "S"); p = put_u(p, edit + 1u); p = put(p, " "); put_u(p, set.kit.vel[edit]); sig = edit << 8 | set.kit.vel[edit]; }
                if (k == 3u) { put_u(w.value, set.kit.p[P_LEN]); sig = set.kit.p[P_LEN]; }
                sig |= (page << 16) | (k << 24);
            } else if (page == PG_GROOVE) {
                static const char *const GR[4] = {"SWING", "CHANCE", "RATCHET", "EUCLID"};
                static const uint8_t PC[8] = {100, 88, 75, 63, 50, 38, 25, 13};
                uint32_t st = seq.ext.st[edit], len = set.kit.p[P_LEN], v = seq_count();
                char *p = w.value;
                w.label = GR[k];
                if (k == 1u || k == 2u) { *p++ = 'S'; p = put_u(p, edit + 1u); *p++ = ' '; }
                if (k == 0u) { put(put_u(p, 50u + seq.ext.swing), "%"); w.bar = seq.ext.swing; w.hi = SWING_MAX; sig = seq.ext.swing; }
                if (k == 1u) { put(put_u(p, PC[ST_CH(st)]), "%"); w.bar = 8 - (int32_t)ST_CH(st); w.hi = 8; sig = edit << 8 | ST_CH(st); }
                if (k == 2u) { *p++ = 'X'; put_u(p, 1u + ST_RT(st)); w.bar = 1 + (int32_t)ST_RT(st); w.hi = 4; sig = edit << 8 | ST_RT(st); }
                if (k == 3u) { p = put_u(p, v); *p++ = '/'; put_u(p, len); w.bar = (int32_t)v; w.hi = (int32_t)len; sig = len << 8 | v; }
                sig |= (page << 16) | (k << 24);
            } else if (page == PG_CHAIN) {
                static const char *const CL[4] = {"ENTRY", "KIT", "REPEAT", "CHAIN"};
                uint32_t is = ch_sel < seq.n, now = chain_now();
                char *p = w.value;
                w.label = CL[k];
                if (k == 0u) { p = put_u(p, ch_sel + 1u); *p++ = '/'; put_u(p, seq.n); sig = ch_sel << 4 | seq.n; }
                if (k == 1u) { if (is) put_u(p, seq.e[ch_sel].kit + 1u); else put(p, "ADD"); sig = is ? seq.e[ch_sel].kit : 99u; }
                if (k == 2u) { if (is) { *p++ = 'X'; put_u(p, seq.e[ch_sel].reps); } sig = is ? seq.e[ch_sel].reps : 0u; }
                if (k == 3u) {
                    p = put(p, seq.on ? "ON" : "OFF"); sig = seq.on << 8 | now;
                    if (now) { *p++ = ' '; p = put_u(p, now); *p++ = '/'; put_u(p, seq.n); sig |= seq.n << 4; }   /* the entry that plays */
                }
                sig |= (page << 16) | (k << 24);
            } else if (page == PG_MORPH) {
                if (k == 0u) { w.label = "TO"; put_u(put(w.value, "KIT "), mo_to + 1u); sig = mo_to; }
                else if (k == 1u) { w.label = "MORPH"; put_u(w.value, mo_pos); w.bar = (int32_t)mo_pos; w.hi = 127; sig = mo_pos; }
                else { w.label = ""; sig = 0; }
                sig |= (page << 16) | (k << 24);
            } else if (page >= PG_DELAY && page < PG_MORPH) {
                uint32_t fi = fx_knob(page, k), v = fi < NFX ? fx_get(&set.kit, fi) : 0u;
                if (fi < NFX) {
                    w.label = FX_NAME[fi]; w.bar = (int32_t)v; w.hi = FX_HI[fi];
                    if (fi == X_TIME) put(w.value, L_TIME[v]);
                    else if (fi == X_RATE) {
                        char *p = put_u(w.value, fx_chz(v) / 100u);
                        *p++ = '.'; *p++ = (char)('0' + fx_chz(v) / 10u % 10u); *p++ = (char)('0' + fx_chz(v) % 10u);
                        put(p, " HZ");
                    } else if ((fi == X_DMIX || fi == X_CMIX || fi == X_RMIX || fi == X_DRIVE) && !v) put(w.value, "OFF");
                    else if (fi == X_DRIVE) put(put_u(put(w.value, "+"), v), " DB");
                    else put_u(w.value, v);
                } else w.label = "";
                sig = page << 16 | k << 24 | v;
            } else {
                static const char *const GL[4] = {"MIDI CH", "SYNC", "TEMPO", "SPEAKER"};
                w.label = GL[k];
                if (k == 0u) { if (set.ch) put_u(w.value, set.ch); else put(w.value, "OMNI"); sig = set.ch; }
                if (k == 1u) { put(w.value, set.sync_int ? "INTERNAL" : "AUTO"); sig = set.sync_int; }
                if (k == 2u) { put_u(w.value, set.tempo); w.bar = set.tempo; w.lo = 40; w.hi = 240; sig = set.tempo; }
                if (k == 3u) { put(w.value, set.flags & F_SPK_OFF ? "OFF" : "ON"); sig = set.flags & F_SPK_OFF; }
                sig |= (page << 16) | (k << 24);
            }
            if (sig != sig_row[k]) {
                sig_row[k] = sig;
                if (page == PG_SEQ) draw_row(ROW_Y + k * 32u, 32, &w);
                else draw_row(ROW_Y + k * 44u, 40, &w);
            }
        }
        {
            uint32_t ps = clk_run ? seq_pos % 8u : 8u, h = 0;
            for (s = 0; s < 8u; s++) h = h * 31u + (uint8_t)set.kit.pitch[s] * 131u + set.kit.vel[s] + seq.ext.st[s] * 8191u;
            sig = h ^ (ps << 28) ^ (edit << 24) ^ ((uint32_t)set.kit.p[P_LEN] << 20);
            if (sig != sig_steps) {
                sig_steps = sig;
                if (page == PG_SEQ) draw_steps(ps, edit, set.kit.p[P_LEN]);
                else draw_strip(ps, set.kit.p[P_LEN]);
            }
        }
        /* the line below: a message; the page's switch (SEL); on SEQ and GLOBAL the transport; else the kit's name */
        if (msg && fm1_ms - msg_t > 1500u) msg = 0;
        {
            uint32_t sw = page < 5u ? PAGE_SEL[page] : 255u, stat = page == PG_SEQ || page == PG_GLOBAL, bpm = (clock_bpm10() + 5u) / 10u;
            if (meter && fm1_ms - meter_t >= 500u) { meter_t = fm1_ms; meter_pc = audio_load(0); if (meter_pc > 999u) meter_pc = 999; }
            if (msg) sig = (uint32_t)(uintptr_t)msg | 1u << 31;
            else if (meter && page == PG_GLOBAL) sig = 3u << 28 | meter_pc << 14 | meter_n(audio_usb_gaps() - meter_usb0) << 7 | meter_n(audio_dac_gaps() - meter_dac0);
            else if (stat) sig = clk_run | (uint32_t)clk_ext() << 1 | (uint32_t)(oct + 2) << 2 | bpm << 5 | 1u << 30;
            else if (page == PG_GROOVE) sig = 1u << 26;
            else if (page == PG_CHAIN) sig = 1u << 25 | (ch_sel < seq.n ? seq.e[ch_sel].kit : 99u);
            else if (page == PG_DELAY) sig = 1u << 27 | fx_get(&set.kit, X_PING);
            else if (page == PG_MORPH) sig = 1u << 26 | mo_to;
            else sig = sw != 255u ? 1u << 29 | sw << 8 | set.kit.p[sw] : 1u << 28 | set.slot;
            if (sig != sig_stat) {
                char t[24], *p = t;
                sig_stat = sig;
                if (msg) draw_foot(msg, C_ACC);
                else if (meter && page == PG_GLOBAL) { put_meter(p); draw_foot(t, C_TXT); }
                else if (stat) {
                    p = put(p, clk_ext() ? "SYNC " : clk_run ? "RUN " : "STOP ");
                    p = put_u(p, bpm); p = put(p, "  OCT "); put_i(p, oct);
                    draw_foot(t, C_TXT);
                } else if (page == PG_GROOVE) draw_foot("SEL: ROTATE", C_TXT);
                else if (page == PG_CHAIN) draw_foot(ch_sel < seq.n ? KIT_NAME[seq.e[ch_sel].kit] : "KNOB 2: ADD A KIT", C_TXT);
                else if (page == PG_DELAY) draw_foot(fx_get(&set.kit, X_PING) ? "SEL: PING PONG" : "SEL: MONO", C_TXT);
                else if (sw != 255u) {
                    p = put(p, sw == P_VCA_ATK ? "SEL: ATTACK " : "SEL: "); put(p, PM[sw].lab[set.kit.p[sw]]);
                    draw_foot(t, C_TXT);
                } else draw_foot(KIT_NAME[page == PG_MORPH ? mo_to : set.slot], C_TXT);
            }
        }
        idle_ok = 0;
    }
}

#ifndef FM1_WEB
static void app_main(void)
{
    app_init();
    for (;;) app_pass();
}
#endif
