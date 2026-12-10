# Afterlight

Afterlight is a large stereo reverb for the OP-XY send tracks. Stereo diffusion
spreads the attack into a four-line feedback network. Slow, independent delay
modulation moves the tail, and Bloom shifts the return toward later reflections.

Press any encoder on the send FX page to switch between the two rows.

| Row | Encoder | Effect |
| --- | --- | --- |
| 1 | Decay | Extends the nominal low-frequency decay from 0.8 to 24 seconds at minimum Size. |
| 1 | Air | Raises the damping filter cutoff so more high frequencies survive each pass. |
| 1 | Drift | Adds slow pitch movement inside the tail. |
| 1 | Bloom | Moves the wet return toward staggered, later reflections. |
| 2 | Size | Expands the tank up to 2.25 times, extending the space and decay together. |
| 2 | Predelay | Adds up to 170 ms before the first reflections. |
| 2 | Width | Widens the existing stereo return, from the original spread to twice its side level. |
| 2 | Bass | Lets more bass drive the reverb, lowering the input high-pass cutoff from about 92 to 30 Hz. |

The effect preserves the dry signal. Set the amount with each source track's
send. The four added controls start at zero, with the original delay scale,
predelay, stereo spread and bass voicing. The wet network runs at one quarter
of the device sample rate, with filtered input and interpolated output.

| Audition setting | Decay | Air | Drift | Bloom | Size | Predelay | Width | Bass |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Init | 46 | 60 | 0 | 24 | 0 | 0 | 0 | 0 |
| Clear Hall | 28 | 75 | 12 | 8 | 0 | 0 | 0 | 0 |
| Night Sea | 70 | 22 | 46 | 54 | 0 | 0 | 0 | 0 |
| Slow Light | 87 | 64 | 78 | 100 | 0 | 0 | 0 | 0 |
| Deep Orbit | 94 | 72 | 62 | 78 | 86 | 22 | 88 | 60 |

## Audition your own file

With Python 3, FFmpeg and a C++11 compiler installed, run this from the
Afterlight folder. It uses the SDK headers from the sibling `open-xy` checkout.

```sh
python3 tools/audition.py input.wav --out ../afterlight-listens --wet-only
```

The renderer uses the same fixed-point effect as the OP-XY build. It exports
aligned, stereo 24-bit WAVs at 44.1 kHz with the same dry level in every mix.
Use `--wet` to change the return gain and `--tail` to extend the post-input
silence. The audition mix keeps the source at unity before any shared headroom
trim. Device levels depend on your project and send settings.

## Develop and test

```sh
python ../open-xy/sdk.py test --machine . --firmware
```

Run the [device checklist](QA.md) on a development build. Collect on-device
CPU measurements before submitting a catalog entry. Keep firmware and stock
content outside the source checkout.

[Machine development instructions](AGENTS.md) · [Firmware builds](https://github.com/etcetc000/open-xy/blob/staging/docs/build.md) · [Hardware profiling](https://github.com/etcetc000/open-xy/blob/staging/docs/profiling.md)

The source is covered by [LICENSE](LICENSE).
