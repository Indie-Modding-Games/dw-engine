#!/usr/bin/env python3
"""Builds the weather's sounds (packages/content/packs/game/sound/weather/{rain,wind,thunder}.wav): our own synthesized
rain hiss with drops, a long soft gust and a thunder crack with its rumble, 16-bit mono WAV at 22050 Hz, for
apps/game's WeatherAmbience. Made from seeded noise by this script, so they are ours (CC0, see the folder's
license.txt) and the output is the same on every run. Standard library only.

Usage: packages/tooling/art/make_weather_sounds.py [output folder]
"""

import math
import random
import struct
import sys
from pathlib import Path

RATE = 22050


class OnePole:
    """A one-pole low-pass at `cutoff` Hz; high() gives the matching high-pass of the same input."""

    def __init__(self, cutoff):
        self.a = math.exp(-2.0 * math.pi * cutoff / RATE)
        self.y = 0.0

    def low(self, x):
        self.y = (1.0 - self.a) * x + self.a * self.y
        return self.y

    def high(self, x):
        return x - self.low(x)


class BandPass:
    """A resonant band-pass (RBJ biquad, constant peak gain) whose centre can move every sample."""

    def __init__(self, q):
        self.q = q
        self.x1 = self.x2 = self.y1 = self.y2 = 0.0

    def run(self, x, centre):
        w = 2.0 * math.pi * centre / RATE
        alpha = math.sin(w) / (2.0 * self.q)
        a0 = 1.0 + alpha
        b0, b2 = alpha / a0, -alpha / a0
        a1, a2 = -2.0 * math.cos(w) / a0, (1.0 - alpha) / a0
        y = b0 * x + b2 * self.x2 - a1 * self.y1 - a2 * self.y2
        self.x2, self.x1 = self.x1, x
        self.y2, self.y1 = self.y1, y
        return y


def normalised(samples, peak):
    top = max(abs(s) for s in samples) or 1.0
    return [s * peak / top for s in samples]


def rain(seconds=4.0):
    rng = random.Random(7101)
    count = int(seconds * RATE)
    hiss_low, hiss_high, drop_tone = OnePole(5200.0), OnePole(700.0), BandPass(2.5)
    hiss = [hiss_high.high(hiss_low.low(rng.uniform(-1.0, 1.0))) for _ in range(count)]
    drops = [0.0] * count
    for _ in range(int(seconds * 70)):
        start = rng.randrange(count)
        loud = rng.uniform(0.2, 1.0) ** 2
        centre = rng.uniform(1800.0, 4200.0)
        length = int(RATE * rng.uniform(0.01, 0.03))
        for i in range(length):
            env = loud * math.exp(-6.0 * i / length)
            drops[(start + i) % count] += env * drop_tone.run(rng.uniform(-1.0, 1.0), centre)
    return normalised([0.75 * h + 1.6 * d for h, d in zip(hiss, drops)], 0.6)


def wind(seconds=8.0):
    """A long soft swell: the game plays them over each other, so they join in one breath of air."""
    rng = random.Random(7202)
    count = int(seconds * RATE)
    band, rumble, soft = BandPass(0.9), OnePole(220.0), OnePole(900.0)
    out = []
    for i in range(count):
        t = i / count
        swell = math.sin(math.pi * t) ** 2
        flutter = 1.0 + 0.1 * math.sin(2.0 * math.pi * 0.7 * t * seconds) * math.sin(math.pi * t)
        centre = 260.0 + 220.0 * swell + 40.0 * math.sin(2.0 * math.pi * 0.35 * t * seconds)
        noise = rng.uniform(-1.0, 1.0)
        out.append(swell * flutter * (soft.low(band.run(noise, centre)) + 0.5 * rumble.low(noise)))
    return normalised(out, 0.15)


def thunder(seconds=5.5):
    rng = random.Random(7303)
    count = int(seconds * RATE)
    crack_low, crack_high = OnePole(3500.0), OnePole(180.0)
    rumble_low, rumble_lower = OnePole(160.0), OnePole(90.0)
    swells = [(0.0, 1.0)] + [(rng.uniform(0.25, 2.8), rng.uniform(0.35, 0.8)) for _ in range(4)]
    brown = 0.0
    out = []
    for i in range(count):
        t = i / RATE
        noise = rng.uniform(-1.0, 1.0)
        crack = crack_high.high(crack_low.low(noise)) * math.exp(-t / 0.07) * 1.4
        brown = 0.995 * brown + 0.06 * noise
        level = sum(loud * (1.0 - math.exp(-(t - at) / 0.08)) * math.exp(-(t - at) / 1.1)
                    for at, loud in swells if t >= at)
        tail = min(1.0, (seconds - t) / 0.6)
        out.append((crack + 2.2 * rumble_lower.low(rumble_low.low(brown)) * level) * tail)
    return normalised(out, 0.8)


def wav(path, samples):
    frames = b"".join(struct.pack("<h", max(-32768, min(32767, round(s * 32767)))) for s in samples)
    header = struct.pack("<4sI4s4sIHHIIHH4sI", b"RIFF", 36 + len(frames), b"WAVE", b"fmt ", 16, 1, 1, RATE,
                         RATE * 2, 2, 16, b"data", len(frames))
    path.write_bytes(header + frames)


def main():
    folder = Path(sys.argv[1]) if len(sys.argv) > 1 else (
        Path(__file__).resolve().parents[2] / "content" / "packs" / "game" / "sound" / "weather")
    folder.mkdir(parents=True, exist_ok=True)
    for name, make in (("rain", rain), ("wind", wind), ("thunder", thunder)):
        wav(folder / f"{name}.wav", make())
        print(folder / f"{name}.wav")


if __name__ == "__main__":
    main()
