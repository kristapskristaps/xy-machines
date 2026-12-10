"""Render level-comparable stereo WAVs with the machine's actual effect code."""

import argparse
from array import array
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import wave

RATE = 44100
Q31 = 2**31
MACHINE = Path(__file__).resolve().parents[1]


def write_wave(path, samples, gain):
    with wave.open(str(path), "wb") as audio:
        audio.setparams((2, 3, RATE, 0, "NONE", "not compressed"))
        frames = bytearray()
        for sample in samples:
            value = max(-8388608, min(8388607, round(sample * gain * 8388608)))
            frames.extend(value.to_bytes(3, "little", signed=True))
        audio.writeframes(frames)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path, help="Audio file readable by ffmpeg")
    parser.add_argument("--out", type=Path, required=True, help="New folder for the renders")
    parser.add_argument("--sdk", type=Path, default=MACHINE.parent / "open-xy")
    parser.add_argument("--tail", type=float, default=20, help="Seconds after the dry signal")
    parser.add_argument("--wet", type=float, default=1.0, help="Return gain in the audition mix")
    parser.add_argument("--wet-only", action="store_true", help="Export isolated returns as well")
    args = parser.parse_args()
    if not 0 <= args.wet <= 4 or not 1 <= args.tail <= 60:
        parser.error("--wet must be 0..4 and --tail must be 1..60 seconds")
    if args.out.exists():
        parser.error("--out must be a new folder")

    source = array("i")
    raw = subprocess.check_output([
        "ffmpeg", "-v", "error", "-i", str(args.input),
        "-map", "0:a:0", "-ac", "2", "-ar", str(RATE), "-f", "s32le", "-"
    ])
    source.frombytes(raw)
    if not source:
        parser.error("input file has no audio frames")
    if sys.byteorder == "big":
        source.byteswap()
    length = len(source) + 2 * round(args.tail * RATE)
    source.extend([0] * (length - len(source) + (-length % 128)))

    definition = json.loads((MACHINE / "definition.json").read_text())
    dry = array("f", (sample / Q31 for sample in source))
    renders = {"00-Dry": dry}
    with tempfile.TemporaryDirectory() as work:
        renderer = Path(work) / "render"
        subprocess.run([
            "c++", "-std=c++11", "-O3", "-I", str(args.sdk / "sdk" / "include"),
            str(MACHINE / "tools" / "render.cpp"), str(MACHINE / "fx.cpp"), "-o", str(renderer)
        ], check=True)
        for index, (name, preset) in enumerate(definition["presets"].items(), 1):
            values = [str(round(preset[parameter["id"]] * (Q31 - 1)))
                      for parameter in definition["parameters"]]
            result = subprocess.check_output([str(renderer), *values], input=source.tobytes())
            wet = array("i")
            wet.frombytes(result)
            if args.wet_only:
                renders[f"{index:02d}-{name}-WetOnly"] = array("f", (sample * args.wet / Q31 for sample in wet))
            renders[f"{index:02d}-{name}"] = array("f", (a + b * args.wet / Q31 for a, b in zip(dry, wet)))

    peak = max(max(max(samples), -min(samples)) for samples in renders.values())
    gain = min(1.0, 0.89 / peak) if peak else 1.0
    args.out.mkdir(parents=True)
    for name, samples in sorted(renders.items()):
        write_wave(args.out / f"{name}.wav", samples, gain)
    print(f"{len(renders)} stereo WAVs, {len(source) / (2 * RATE):.2f} s each, shared gain {gain:.3f}")


if __name__ == "__main__":
    main()
