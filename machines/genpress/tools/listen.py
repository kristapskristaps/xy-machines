"""Render original drum and electric piano loop through the production callback."""

import subprocess
import sys
import wave
from pathlib import Path
import numpy as np

out = Path(sys.argv[1]).resolve()
rate = 44100
rng = np.random.default_rng(42)
phase = np.pi * 2
loop = np.zeros((4 * rate, 2))


def add(t, x, pan=0):
    i = round(t * rate)
    n = min(len(x), len(loop) - i)
    loop[i : i + n] += x[:n, None] * np.array([1 - pan, 1 + pan])


t = np.arange(rate * 2) / rate
for i, chord in enumerate(
    [
        [53, 57, 60, 64, 67],
        [50, 57, 60, 65, 69],
        [48, 55, 59, 62, 64],
        [52, 56, 62, 65, 71],
    ]
):
    for j, key in enumerate(chord):
        f = 440 * 2 ** ((key - 69) / 12)
        bell = np.sin(phase * f * t + 1.4 * np.exp(-9 * t) * np.sin(phase * f * 2 * t))
        add(
            i + 0.012 * j,
            0.076 * bell * (1 - np.exp(-170 * t)) * np.exp(-2.8 * t),
            0.25 * np.sin(j * 3.6),
        )
    add(
        i,
        0.21
        * np.sin(phase * 440 * 2 ** ((chord[0] - 81) / 12) * t)
        * (1 - np.exp(-110 * t))
        * np.exp(-4 * t),
    )
for beat in [0, 0.77, 1.25, 2, 2.77, 3.38]:
    add(
        beat,
        0.53
        * np.sin(phase * (52 * t + 2.25 * (1 - np.exp(-42 * t))))
        * np.exp(-13 * t),
    )
for beat in [0.51, 1.51, 2.51, 3.51]:
    add(
        beat,
        (rng.normal(0, 0.108, len(t)) + 0.2 * np.sin(phase * 189 * t))
        * np.exp(-23 * t),
    )
for i in range(16):
    noise = np.diff(rng.normal(0, 0.04 if i % 2 else 0.025, len(t) + 1))
    add(i / 4 + 0.018 * (i % 2), noise * np.exp(-60 * t), 0.18 * (-1) ** i)
loop *= 0.78 / np.max(abs(loop))
(np.tile(loop, (2, 1)) * 2**31).astype("<i4").tofile(out / "beat.raw")
takes = [loop.copy()]
for params in [
    [0.55, 0.10, 0.55, 0.09, 0.375, 0.72, 0.68, 0],
    [0.36, 0.38, 0.72, 0.16, 0.625, 0.36, 0.38, 0],
    [0.76, 0.64, 0.83, 0.62, 0.875, 0.53, 0.58, 0],
]:
    subprocess.run(
        [out / "render", out / "beat.raw", out / "take.raw", *map(str, params)],
        check=True,
    )
    data = np.fromfile(out / "take.raw", dtype="<i4").reshape(-1, 2) / 2**31
    assert np.max(abs(data)) < 0.99999
    takes.append(data[len(loop) :])
for a in takes:
    a[:100] *= np.linspace(0, 1, 100)[:, None]
    a[-900:] *= np.linspace(1, 0, 900)[:, None]
    a *= 0.12 / np.sqrt(np.mean(a * a))
audio = np.concatenate(takes)
audio *= 0.89 / np.max(abs(audio))
with wave.open(str(out / "Gen-Press.wav"), "wb") as w:
    w.setparams((2, 2, rate, 0, "NONE", "NONE"))
    w.writeframes((audio * 32767).astype("<i2").tobytes())
