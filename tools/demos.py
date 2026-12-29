#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The demo sounds (demos/*.mp3): the firmware itself, run on this computer (tests/host.c) and played by scripts as if
at the panel: PRESETS, PLAY and CCs for the knobs. No effects; only the level is raised to -1 dBFS.

  tools/demos.py [name ...]        needs cc, numpy and ffmpeg
"""
import subprocess
import sys
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build" / "demos"
FS = 44100
START = 400                                     # ms: PLAY
PLAY, SEQ, KNOB1, PRESETS = 12, 11, 2, 6        # the button and encoder ids (tests/host.c)
CUT, RES, VCADEC, VCODEC, FM, NOISE = 74, 71, 30, 14, 17, 23
# name: (tempo, [(kit, half bars (8 sixteenths), [(CC, from, to), ...]), ...])
DEMOS = {
    "01-kicks-und-beats": (126, [(10, 4, []), (28, 6, [(CUT, 58, 78)]), (29, 8, [(VCADEC, 70, 88)])]),
    "02-percussion": (118, [(33, 5, []), (35, 5, []), (39, 4, []), (34, 5, [(FM, 46, 100)])]),
    "03-hats-und-noise": (124, [(12, 4, []), (31, 4, []), (32, 4, []), (40, 6, [(VCADEC, 48, 70)])]),
    "04-acid": (132, [(18, 10, [(CUT, 24, 62), (RES, 80, 108)]), (47, 10, [(CUT, 20, 52)])]),
    "05-baesse": (122, [(41, 4, []), (43, 5, [(VCODEC, 50, 90)]), (45, 4, [(FM, 20, 90)]), (46, 6, [])]),
    "06-melodien": (112, [(49, 6, []), (50, 4, []), (51, 4, [(CUT, 56, 76)]), (55, 6, [])]),
    "07-effekte": (104, [(57, 4, []), (59, 3, []), (60, 4, []), (62, 3, []), (64, 4, [])]),
}
# several takes, mixed: name: (tempo, [(kit, enters at half bar, level, [(CC, from, to)]), ...], half bars)
MIXES = {
    "08-mehrspur": (126, [(29, 0, 1.0, []), (31, 4, 0.22, []), (18, 8, 0.55, [(CUT, 26, 58)]), (51, 16, 0.45, [])], 28),
}


def turn(t, enc, n):
    """n steps on an encoder the firmware speeds up (4 detents at once count 16): (lines, the time after)"""
    lines = []
    while n:
        d = 1 if n > 0 else -1
        e, got = (4, 16) if abs(n) >= 16 else (1, 1)
        lines.append(f"{t} enc {enc} {d * e}")
        n -= d * got
        t += 2
    return lines, t


def take(name, tempo, parts):
    """plays the parts, gives the sound from PLAY on, stereo float"""
    half = 60000 / tempo * 2                    # ms, 8 sixteenths
    lines = [f"40 btn {SEQ}"]
    li, _ = turn(60, KNOB1, tempo - 120)             # SEQ page, KNOB 1: TEMPO
    lines += li
    kit, at = 1, 0.0
    for n, (k, bars, sweeps) in enumerate(parts):
        t0 = START + at * half
        li, _ = turn(int(t0) - 40 if n else 200, PRESETS, k - kit)   # PRESETS, just before the bar
        lines += li
        kit = k
        for cc, a, b in sweeps:
            m = int(bars * half / 30)
            last = None
            for i in range(m):
                v = round(a + (b - a) * i / (m - 1))
                if v != last:
                    lines.append(f"{int(t0) + 5 + i * 30} midi 0xB0 {cc} {v}")
                last = v
        at += bars
    stop = START + at * half
    lines += [f"{START} btn {PLAY}", f"{int(stop) - 10} btn {PLAY}", f"{int(stop) + 1500} end"]
    script = OUT / f"{name}.txt"
    script.write_text("\n".join(lines) + "\n")
    subprocess.run([OUT / "host", OUT / name, script], check=True, stdout=subprocess.DEVNULL)
    x = np.frombuffer((OUT / f"{name}.wav").read_bytes()[44:], "<i2").reshape(-1, 2).astype(float) / 32768
    return x[START * FS // 1000:]


def write(name, x):
    fade = FS // 5
    x = x.copy()
    x[-fade:] *= np.linspace(1, 0, fade)[:, None]
    x *= 0.891 / abs(x).max()
    dst = ROOT / "demos" / f"{name}.mp3"
    dst.parent.mkdir(exist_ok=True)
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "s16le", "-ar", str(FS), "-ac", "2", "-i", "-", "-ac", "1", "-map_metadata", "-1",
                    "-c:a", "libmp3lame", "-b:a", "128k", dst], input=(x * 32767).astype("<i2").tobytes(), check=True)
    print(f"{dst.relative_to(ROOT)}  {len(x) / FS:.1f} s  {dst.stat().st_size // 1024} KB")


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    subprocess.run(["cc", "-O2", "-w", "-DDINGHY_HOST", "-DAPP_VER=\"demo\"", "-Ifirmware/hal", "-Ifirmware/src", "-Ifirmware/gen",
                    "-o", OUT / "host", "firmware/src/pochwerk.c"], cwd=ROOT, check=True)
    want = sys.argv[1:] or [*DEMOS, *MIXES]
    for name in want:
        if name in DEMOS:
            write(name, take(name, *DEMOS[name]))
            continue
        tempo, tracks, bars = MIXES[name]
        half = 60 / tempo * 2 * FS
        mix = 0
        for i, (kit, at, level, sweeps) in enumerate(tracks):
            x = take(f"{name}-{i}", tempo, [(kit, bars, sweeps)]) * level
            on = int(at * half)
            x[:on] = 0
            x[on:on + 132] *= np.linspace(0, 1, 132)[:, None]
            mix = mix + x
        write(name, mix)


if __name__ == "__main__":
    main()
