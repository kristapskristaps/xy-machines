# Afterlight

Afterlight is a large stereo reverb for the OP-XY send tracks. Stereo diffusion
spreads the attack into a four-line feedback network. Slow, independent delay
modulation moves the tail, and Bloom shifts the return toward later reflections.

| Encoder | Effect |
| --- | --- |
| Decay | Extends the nominal low-frequency decay from 0.8 to 24 seconds. |
| Air | Raises the damping filter cutoff so more high frequencies survive each pass. |
| Drift | Adds slow pitch movement inside the tail. Set it to zero for a stationary space. |
| Bloom | Fades from the earlier tank output into staggered, later taps. At 100 the first wet reflections arrive about 85 ms after a transient. |

The effect uses the stock FX page and preserves the dry signal. Set the amount
with each source track's send. Values on the page run from 0 to 100.

| Audition setting | Decay | Air | Drift | Bloom |
| --- | ---: | ---: | ---: | ---: |
| Init | 46 | 60 | 0 | 24 |
| Clear Hall | 28 | 75 | 12 | 8 |
| Night Sea | 70 | 22 | 46 | 54 |
| Slow Light | 87 | 64 | 78 | 100 |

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
