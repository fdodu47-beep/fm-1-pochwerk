#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The demo sounds (demos/*.mp3): the firmware itself, run on this computer (tests/host.c) and played by scripts as if
at the panel: PRESETS, PLAY, the pages GROOVE and MORPH, and CCs for the knobs. Stereo, with the firmware's own effects;
only the level is set: to LOUD, or as near as a peak of -1 dBFS allows.

  tools/demos.py [name ...]        needs cc, numpy and ffmpeg
"""
import subprocess
import sys
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build" / "demos"
FS = 44100
LOUD = -15                                      # LUFS, so that no demo jumps out
START, TAIL = 1200, 3500                        # ms: PLAY; what is kept after STOP, for the echoes
SEL, HOME, SAVE, SEQ, PLAY = 3, 8, 9, 11, 12    # the button and encoder ids (tests/host.c)
SELECT, KNOB1, KNOB2, KNOB3, KNOB4, PRESETS = 0, 2, 3, 4, 5, 6
CUT, RES, VCADEC, VCODEC, FM, MORPH, SWING = 74, 71, 30, 14, 17, 9, 118
FB, DMIX, CMIX, RMIX, DRIVE = 76, 94, 93, 91, 92
MIXES_CC = (DMIX, CMIX, RMIX)
T8T, T16D, T8, T8D, T4 = 3, 4, 5, 6, 7       # the delay's TIME


def drive(db):
    return [(DRIVE, db * 4)]


def chorus(mix, rate=40, depth=64):
    return [(79, rate), (95, depth), (CMIX, mix)]


def delay(time, mix, fb=56, tone=70, ping=1):
    return [(75, time * 16 + 8), (FB, fb), (77, tone), (78, ping * 127), (DMIX, mix)]


def reverb(mix, size=70, damp=51):
    return [(12, size), (13, damp), (RMIX, mix)]


# A part: (kit, half bars (8 sixteenths), effects, [(CC, from, to), ...], [(at half bar, what, ...), ...])
#   what: "cc" CC value | "fx" effects | "ratchet" step hits | "chance" step eighths | "euclid" turns of the knob | "rotate"
# name: (tempo, [part, ...])
DEMOS = {
    "01-kicks-und-beats": (126, [
        (10, 4, [], [], []),
        (28, 6, drive(9) + reverb(52, 46, 70), [(CUT, 58, 78)], []),
        (29, 8, drive(7) + delay(T16D, 38, 40, 60) + reverb(44, 40, 70), [(VCADEC, 70, 88)], [(3, "ratchet", 7, 2), (6, "ratchet", 7, 4)])]),
    "02-percussion": (118, [
        (33, 5, delay(T16D, 56, 56) + reverb(49), [], []),
        (35, 5, reverb(75, 84, 40), [], []),
        (39, 4, delay(T16D, 58, 62), [], []),
        (34, 5, drive(6) + delay(T8, 46, 50) + reverb(57, 80), [(FM, 46, 100)], [])]),
    "03-hats-und-noise": (124, [
        (12, 4, delay(T16D, 52, 50, 100), [], [(0, "cc", SWING, 50)]),
        (31, 4, chorus(70) + reverb(57, 60), [], [(0, "cc", SWING, 50)]),
        (32, 4, reverb(73, 90, 30), [], []),
        (40, 6, delay(T8D, 52, 60, 90) + reverb(44), [(VCADEC, 48, 70)], [(2, "ratchet", 4, 3), (4, "ratchet", 8, 4)])]),
    "04-acid": (132, [
        (18, 10, drive(12) + delay(T16D, 52, 60, 74), [(CUT, 24, 62), (RES, 80, 108)], []),
        (47, 10, drive(9) + delay(T16D, 58, 66, 74) + reverb(47, 80), [(CUT, 20, 52)], [])]),
    "05-baesse": (122, [
        (41, 4, chorus(80), [], []),
        (43, 5, drive(8) + chorus(60), [(VCODEC, 50, 90)], []),
        (45, 4, drive(12), [(FM, 20, 90)], []),
        (46, 6, delay(T4, 56, 62, 50) + reverb(60, 84, 70), [], [])]),
    "06-melodien": (112, [
        (49, 6, chorus(60) + delay(T16D, 52, 56) + reverb(73, 88, 40), [], []),
        (50, 4, delay(T16D, 72, 66, 70) + reverb(47), [], []),
        (51, 4, chorus(90) + delay(T8, 52, 56) + reverb(57, 80), [(CUT, 56, 76)], []),
        (55, 6, delay(T4, 52, 50) + reverb(86, 100, 40), [], [])]),
    "07-effekte": (104, [
        (57, 4, delay(T8D, 56, 60), [], []),
        (59, 3, delay(T16D, 52, 60) + reverb(81, 104, 30), [], []),
        (60, 4, drive(10) + chorus(90, 60), [], []),
        (62, 3, reverb(73, 96), [], []),
        (64, 4, delay(T8T, 62, 72, 60) + reverb(65, 100), [], [])]),
    "09-sequencer": (120, [
        (29, 2, reverb(39, 40, 70), [], []),
        (29, 4, reverb(39, 40, 70), [], [(0, "cc", SWING, 80)]),
        (29, 4, reverb(39, 40, 70), [], [(0, "cc", SWING, 80), (0, "ratchet", 4, 2), (0, "ratchet", 8, 4), (0, "ratchet", 6, 3)]),
        (51, 12, delay(T8D, 48, 54) + reverb(52, 76), [], [
            (0, "euclid", -8), (0, "euclid", 3), (3, "euclid", 2), (6, "euclid", 2), (8, "rotate",),
            (9, "chance", 2, 4), (9, "chance", 5, 4), (9, "chance", 7, 4), (9, "ratchet", 3, 2), (9, "ratchet", 6, 3)])]),
    "11-effekt-rundgang": (118, [
        (21, 28, [], [], [(4, "fx", drive(14)), (8, "fx", drive(0) + chorus(110, 45, 80)), (12, "fx", chorus(0) + delay(T8D, 56, 66)),
                         (16, "fx", delay(T8D, 0, 66) + reverb(70, 96, 40)),
                         (20, "fx", drive(8) + chorus(80) + delay(T8D, 46, 62) + reverb(52, 90, 45))])]),
}
# from one kit to another by the MORPH knob, both saved with their effects before: name: (tempo, from, effects, to, effects,
# half bars, [(half bar, half bar, position, position), ...])
MORPHS = {
    "10-morph": (116, 18, drive(8) + delay(T16D, 46, 56), 50, chorus(70) + delay(T8D, 68, 66) + reverb(68, 90),
                 24, [(3, 11, 0, 127), (14, 20, 127, 0)]),
}
# several takes, mixed: name: (tempo, [(kit, enters at half bar, level, effects, [(CC, from, to)]), ...], half bars)
MIXES = {
    "08-mehrspur": (126, [
        (29, 0, 1.0, drive(6) + reverb(36, 36, 80), []),
        (31, 4, 0.22, chorus(80) + reverb(52, 60), []),
        (18, 8, 0.55, drive(9) + delay(T16D, 46, 56, 70), [(CUT, 26, 58)]),
        (51, 16, 0.45, chorus(70) + delay(T8D, 62, 64) + reverb(68, 88), [])], 28),
}


class Script:
    def __init__(self, tempo):
        self.lines, self.kit, self.step = [], 1, 0
        self.half = 60000 / tempo * 2           # ms, 8 sixteenths
        self.add(40, f"btn {SEQ}")
        self.turn(60, KNOB1, tempo - 120)       # SEQ page, KNOB 1: TEMPO
        self.add(180, f"btn {SEQ}")             # SEQ again: GROOVE

    def add(self, t, what):
        self.lines.append(f"{int(t)} {what}")

    def cc(self, t, n, v):
        self.add(t, f"midi 0xB0 {n} {v}")

    def turn(self, t, enc, n, each=()):
        """n steps on an encoder the firmware speeds up (4 detents at once count 16), these CCs after each"""
        while n:
            d = 1 if n > 0 else -1
            e, got = (4, 16) if abs(n) >= 16 else (1, 1)
            self.add(t, f"enc {enc} {d * e}")
            for c in each:
                self.cc(t, *c)
            n -= d * got
            t += 2
        return t

    def load(self, t, kit, fx):
        """PRESETS to the kit, then its effects. A kit comes with its own, which are off: the MIXes go back up at once at
        each kit passed, so the echoes of the last one ring on"""
        t = self.turn(t, PRESETS, kit - self.kit, [c for c in fx if c[0] in MIXES_CC])
        self.kit = kit
        for c in fx:
            self.cc(t, *c)
        return t + 4

    def sweep(self, t0, secs, cc, a, b):
        m = max(2, int(secs * 1000 / 30))
        last = None
        for i in range(m):
            v = round(a + (b - a) * i / (m - 1))
            if v != last:
                self.cc(t0 + 5 + i * 30, cc, v)
            last = v

    def groove(self, t, what, *arg):            # the page GROOVE; 2 ms a move
        if what == "cc":
            self.cc(t, *arg)
        elif what == "fx":
            for c in arg[0]:
                self.cc(t, *c)
        elif what == "rotate":
            self.add(t, f"btn {SEL}")
        elif what == "euclid":
            for i in range(abs(arg[0])):
                self.add(t + 2 * i, f"enc {KNOB4} {1 if arg[0] > 0 else -1}")
            return t + 2 * abs(arg[0])
        else:
            step, n = arg[0] - 1, arg[1]
            if step != self.step:
                self.add(t, f"enc {SELECT} {step - self.step}")
                self.step = step
            self.add(t + 2, f"enc {KNOB3} {n - 1}" if what == "ratchet" else f"enc {KNOB2} {n - 8}")
        return t + 4

    def run(self, name, bars):
        """PLAY, STOP after so many half bars -> the sound from PLAY on, stereo float"""
        stop = START + bars * self.half
        self.add(START, f"btn {PLAY}")
        self.add(stop - 10, f"btn {PLAY}")
        self.add(stop + TAIL, "end")
        script = OUT / f"{name}.txt"
        script.write_text("\n".join(self.lines) + "\n")
        subprocess.run([OUT / "host", OUT / name, script], check=True, stdout=subprocess.DEVNULL)
        x = np.frombuffer((OUT / f"{name}.wav").read_bytes()[44:], "<i2").reshape(-1, 2).astype(float) / 32768
        return x[START * FS // 1000:]


def take(name, tempo, parts):
    s, at = Script(tempo), 0.0
    for n, (kit, bars, fx, sweeps, moves) in enumerate(parts):
        t0 = START + at * s.half
        t = s.load(int(t0) - 60 if n else 200, kit, fx)   # just before the bar
        for cc, a, b in sweeps:
            s.sweep(t0, bars * s.half / 1000, cc, a, b)
        for when, *what in moves:
            u = int(t0 + when * s.half) - 50
            t = s.groove(max(t, u), *what)
        at += bars
    return s.run(name, at)


def morph(name, tempo, a, fxa, b, fxb, bars, ways):
    s = Script(tempo)
    s.load(200, b, fxb)
    s.add(300, f"btn {SAVE}")
    s.load(500, a, fxa)
    s.add(700, f"btn {HOME}")
    s.add(710, f"btn {HOME}")                   # HOME again: MORPH
    s.turn(720, KNOB1, b - 2)                   # the kit to go to, from 2 at power-on
    for t0, t1, p, q in ways:
        s.sweep(START + t0 * s.half, (t1 - t0) * s.half / 1000, MORPH, p, q)
    return s.run(name, bars)


def write(name, x):
    loud = np.nonzero(abs(x).max(1) > 0.002)[0]
    x = x[:min(len(x), loud[-1] + FS // 5)].copy()   # (the last echo, not the silence behind it)
    fade = min(len(x), FS)
    x[-fade:] *= np.linspace(1, 0, fade)[:, None] ** 2
    x *= 0.891 / abs(x).max()
    ff = ["ffmpeg", "-hide_banner", "-f", "s16le", "-ar", str(FS), "-ac", "2", "-i", "-"]
    r = subprocess.run([*ff, "-af", "ebur128", "-f", "null", "-"], input=(x * 32767).astype("<i2").tobytes(), capture_output=True, check=True)
    lufs = float(r.stderr.decode().rsplit("I:", 1)[1].split("LUFS")[0])
    x *= min(1, 10 ** ((LOUD - lufs) / 20))
    dst = ROOT / "demos" / f"{name}.mp3"
    dst.parent.mkdir(exist_ok=True)
    subprocess.run([*ff, "-v", "error", "-y", "-map_metadata", "-1", "-c:a", "libmp3lame", "-b:a", "192k", dst],
                   input=(x * 32767).astype("<i2").tobytes(), check=True)
    print(f"{dst.relative_to(ROOT)}  {len(x) / FS:.1f} s  {dst.stat().st_size // 1024} KB")


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    subprocess.run(["cc", "-O2", "-w", "-DDINGHY_HOST", "-DAPP_VER=\"demo\"", "-Ifirmware/hal", "-Ifirmware/src", "-Ifirmware/gen",
                    "-o", OUT / "host", "firmware/src/pochwerk.c"], cwd=ROOT, check=True)
    for name in sys.argv[1:] or sorted([*DEMOS, *MORPHS, *MIXES]):
        if name in DEMOS:
            write(name, take(name, *DEMOS[name]))
            continue
        if name in MORPHS:
            write(name, morph(name, *MORPHS[name]))
            continue
        tempo, tracks, bars = MIXES[name]
        half = 60 / tempo * 2 * FS
        mix = 0
        for i, (kit, at, level, fx, sweeps) in enumerate(tracks):
            x = take(f"{name}-{i}", tempo, [(kit, bars, fx, sweeps, [])]) * level
            on = int(at * half)
            x[:on] = 0
            x[on:on + 132] *= np.linspace(0, 1, 132)[:, None]
            mix = mix + x
        write(name, mix)


if __name__ == "__main__":
    main()
