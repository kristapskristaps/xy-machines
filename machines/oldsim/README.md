# Old Sim

Old Sim is a stereo send effect derived from Gen Tape in xy-machines at c10e493. It keeps Gen Tape's fixed-point saturation, transport, interpolator and dropout engine. It has a separate machine ID so both effects can coexist. See LICENSE for the original MIT attribution.

On FX I or FX II, choose Old Sim, turn up the send and press an encoder to change pages. Start on page two and pick a model. Dry fades out the wet return as the stock mixer restores the source.

| Setting | Wow | Flutter | Drive | Wear | Model | Squeeze | Noise | Dry |
|---|---:|---:|---:|---:|---|---:|---:|---:|
| Warm vinyl | 27 | 13 | 30 | 6 | vinyl | 20 | 0 | 0 |
| Crushed tape | 27 | 13 | 96 | 6 | cass | 93 | 0 | 0 |
| Dusty break | 55 | 10 | 55 | 9 | vinyl | 72 | 68 | 0 |
| Soft keys | 36 | 38 | 72 | 16 | cass | 36 | 38 | 0 |
| Worn copy | 76 | 64 | 83 | 62 | dub | 53 | 58 | 0 |

Vinyl and cassette progressively soften the top end as Drive rises. Above 50%, Drive fades in a second soft saturation stage. Raising Squeeze increases its contribution and shortens compressor release. Set Noise to zero to hear the distortion on its own. For a warm crackle try Vinyl with Noise around 55–65%. Noise raises short grains independently of the quieter background hiss. Start around 30% for occasional subtle ticks. Small ticks gather in a rougher patch of the rotation. Each has a rounded attack and a quieter return, with a different duration from the deeper pops. Occasional softer, longer pops sit near the stereo center. Both fade with the music. Drive and Squeeze can still push the music hard independently.

All numeric controls are percentages. These are starting settings to dial in manually.

- **Clean** starts flat with a 512-frame delay. **Vinyl** adds a bass shelf, rounded 33⅓ RPM drift with Wow and sparse stereo-linked dust with Noise. **Cass** has smooth band-limited hiss that darkens with Wear and drifts slightly in tone. It adds no vinyl pops. **Dub** darkens the recording and adds differential movement.
- **Squeeze** uses both input peaks together ahead of the delay to shape transients and bring up quieter sounds. **Drive** warms the body of the sound. **Wear** ages the cassette by reducing high frequencies before introducing dropouts and pitch snags. Vinyl Squeeze adjusts its detector to recent peaks even on quiet sends. For gentle movement try 35%, or push to 75% for a stronger dip after each kick. Noise follows a stereo average of the send and fades out in rests. The adapter raises the input by eight bits and scales it back on return. Reduce summed send levels if loud sources clip.

## Development

Run `python ../open-xy/sdk.py test --machine .`. Rebuild tables with `python tools/generate_tables.py`. For the four-take comparison, use an external output folder and Python with NumPy.

```sh
out=$(mktemp -d)
clang++ -O2 -std=c++11 -I../open-xy/sdk/include tools/render.cpp -o "$out/render"
python3 tools/listen.py "$out"
```

Gen-Press.wav has four seconds each of the dry loop, vinyl, cassette and dub. The sections are level matched for listening. The renderer is the host build of the actual callback. See QA.md for device checks. Hardware CPU and listening tests are pending.

Follow the SDK's [firmware build guide](https://github.com/etcetc000/open-xy/blob/staging/docs/build.md)
and [hardware profiling workflow](https://github.com/etcetc000/open-xy/blob/staging/docs/profiling.md).
Keep firmware and stock content outside every checkout. Commit the machine,
build with profiling enabled, install when authorized and collect a run
(see its "Collect a run" section). Run `sdk.py profile report` and inspect both
average CPU (`block_percent`) and worst observed block CPU (`peak_percent`).
The peak is the largest measured block across all settings and captures, never
an average of peaks. A clipped peak cannot be published as an exact measurement.
Aim for at most 3.5% of the block budget for both average and peak CPU;
exceeding either recommendation warns but does not reject the submission.
The host estimate printed by `test` cannot substitute for those measurements.

For the builder, follow [catalog submission](https://github.com/etcetc000/open-xy/blob/staging/docs/catalog.md#submit-a-machine).
Every new or changed draft/published entry needs a hardware CPU record tied to
its pinned commit, including average and peak CPU. Copy the complete `cpu` member
from the generated `catalog-cpu.json` into the catalog entry before submitting.
Existing captures can be reprocessed offline to add the peak; no new device run
is needed if the exact source and measured package still match.
Hardware validation may be performed by a maintainer if you
do not own an XY. Publication remains pending until that evidence is available.

## Transport screen

The screen switches between a turntable for Vinyl and a cassette transport for the other models. The header shows the selected model. The pointer responds to Drive and the XY's overall output levels. The transport follows the same levels and respects reduced motion. The indication reflects the master mix, including other tracks.

Wow and Flutter change transport movement. Wear adds scratches. The right-hand bars show Squeeze, specks indicate Noise and the horizontal slider shows Dry. Regenerate the artwork with `python3 tools/panel.py`. The two-page header template is from the Open-XY SDK.
