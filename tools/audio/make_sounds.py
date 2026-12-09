#!/usr/bin/env python3
"""Generate Card Table's sound effects into assets/ (22050 Hz, mono, 16-bit
WAV), synthesised in code and deterministic. Run:

    python -I tools/audio/make_sounds.py [--out assets]
"""
import argparse
import math
import os
import random
import struct
import wave

RATE = 22050


def write(path, samples):
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b"".join(struct.pack("<h", max(-32767, min(32767, int(s * 32767)))) for s in samples))


def env(i, n, attack=0.01, decay=6.0):
    t = i / RATE
    a = min(1.0, t / attack) if attack > 0 else 1.0
    return a * math.exp(-decay * t / (n / RATE))


def click():
    n = int(RATE * 0.04)
    return [0.5 * math.sin(2 * math.pi * 1800 * i / RATE) * env(i, n, 0.001, 8) for i in range(n)]


def card(rng):
    # A short filtered noise burst: a card snapping onto the table.
    n = int(RATE * 0.09)
    out, lp = [], 0.0
    for i in range(n):
        lp = lp * 0.55 + rng.uniform(-1, 1) * 0.45
        out.append(0.8 * lp * env(i, n, 0.002, 7))
    return out


def shuffle(rng):
    # A run of quick riffles.
    out = []
    for k in range(14):
        burst = card(rng)
        gap = int(RATE * (0.025 + 0.01 * rng.random()))
        out += [s * (0.5 + 0.5 * k / 14) for s in burst[: int(len(burst) * 0.6)]] + [0.0] * gap
    return out


def chime(freqs, length=0.5, gap=0.0):
    out = []
    for f in freqs:
        n = int(RATE * length)
        out += [0.35 * (math.sin(2 * math.pi * f * i / RATE) + 0.3 * math.sin(4 * math.pi * f * i / RATE))
                * env(i, n, 0.005, 4) for i in range(n)]
        out += [0.0] * int(RATE * gap)
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default="assets")
    a = ap.parse_args()
    rng = random.Random(3)
    os.makedirs(a.out, exist_ok=True)
    write(os.path.join(a.out, "sfx_click.wav"), click())
    write(os.path.join(a.out, "sfx_card.wav"), card(rng))
    write(os.path.join(a.out, "sfx_shuffle.wav"), shuffle(rng))
    write(os.path.join(a.out, "sfx_turn.wav"), chime([880, 1320], 0.18))
    write(os.path.join(a.out, "sfx_win.wav"), chime([523, 659, 784, 1046], 0.16) + chime([1046], 0.6))
    print("wrote 5 sounds to", a.out)


if __name__ == "__main__":
    main()
