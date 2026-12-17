# Auto Tune hardware measurements

## Local revision, host comparison only

No hardware timings are available for this fork yet. The device numbers below describe upstream only. Build bench/timing.cpp with clang++ -O2 -std=c++11 and include the extension directory and the SDK sdk/include directory. Compare against the original extension by changing only the first include path. Each run processes 84,000 stereo blocks per case. Twelve alternating runs per version on the development Mac gave these median nanoseconds per block.

| Workload | Upstream | Local |
|---|---:|---:|
| Smooth 100% | 629.1 | 627.3 |
| Smooth 67% | 630.5 | 622.4 |
| Hard 100% | 666.9 | 665.7 |
| Hard plus Choir, compression and de-essing | 2936.0 | 2945.0 |

These medians cannot predict Blackfin peaks. Profile the complete chain on the device before publication.

## v0.2.1 review measurement

Measured on OP-XY OS 1.2.1, SDK `429783f8`, with the production DSP at
`3bea2e7b9550ed7dbe5b9f92fcb72c08ce5fcbe5`. The diagnostic used a private tuner
and dynamics instance, 1,500 blocks per case, and timed preparation and processing.
Stock routing and mixing are excluded. The complete capture contained 31 reports,
including 21 Auto Tune workloads. No Auto Tune peaks clipped.

Diagnostic OS SHA-256:
`e9b44fb5777da28aa20d4ade0cfb2ad572f8b988b93d4aff95b81589b62041f1`.

| Workload | Average | Worst observed block |
| --- | ---: | ---: |
| Auto Tune: Off, phrase | 0.026% | 0.122% |
| Auto Tune: Smooth, phrase | 2.942% | 5.032% |
| Auto Tune: Hard, phrase | 3.691% | 6.561% |
| Auto Tune: Hard, quiet | 3.682% | 6.345% |
| Auto Tune: Hard, low vowel | 3.813% | 6.073% |
| Auto Tune: Hard, noise | 2.731% | 4.709% |
| Auto Tune: Hard, silence | 0.847% | 2.448% |
| Auto Tune: Hard, third up | 5.270% | 8.270% |
| Auto Tune: Hard, third down | 5.264% | 9.056% |
| Auto Tune: Hard, double | 5.463% | 9.056% |
| Auto Tune: Hard, thirds | 6.726% | 10.465% |
| Auto Tune: Hard, triad | 6.748% | 10.370% |
| Auto Tune: Hard, octaves | 6.699% | 9.491% |
| Auto Tune: Hard, Choir | 8.208% | 11.341% |
| Auto Tune: Off, Choir | 6.281% | 9.918% |
| Auto Tune: Hard, Choir and dynamics, loud | 9.004% | 12.862% |
| Auto Tune: Hard, Choir and dynamics, quiet | 8.829% | 12.425% |
| Auto Tune: Hard, Choir and dynamics, low vowel | 9.168% | 12.543% |
| Auto Tune: Hard, Choir and dynamics, noise | 3.507% | 5.426% |
| Auto Tune: Hard, Choir and dynamics, silence | 1.447% | 3.383% |
| Auto Tune: Off, dynamics, loud | 0.829% | 2.565% |

The highest average was **9.168%**, on the low vowel with Hard tuning, Choir
and dynamics. The worst observed block was **12.862%**, on the loud phrase
with those settings. Hard tuning without harmonies reached **3.813%** average
(low vowel) and **6.561%** peak (phrase). These observations describe the tested
workloads. Choir remains CPU-high.

## Earlier Vocal FX measurements

**Choir is CPU-high**, especially with Hard tuning, Compress and De-ess enabled.
The table reports DSP time as a share of the stock 580,352-cycle audio block
budget. Each workload ran for 1,500 blocks of 64 frames on an OP-XY with OS
1.2.1, optimized Checkpoint and a 4 MiB layout. The timer covered control
preparation and Vocal FX processing on private state. Stock mixing, routing
and project playback were outside the measurement.

| Workload | Average | Worst observed block |
| --- | ---: | ---: |
| Choir at 70% Blend, Tune Off, stereo phrase | 5.711% | 8.836% |
| Hard + Choir, stereo phrase | 7.056% | 11.496% |
| Hard + Choir + dynamics, stereo low vowel | 7.933% | 12.091% |
| Hard + Choir + dynamics, mono low vowel through the stereo renderer | 7.800% | 13.178% |
| Hard + Choir + dynamics, mono low vowel through the mono fast path | 6.748% | 9.793% |
| Hard + Choir + dynamics, mono loud phrase through the mono fast path | 6.719% | 11.727% |

The fixed-key workloads use C major, 100% Tune Amount and 70% Harmony Blend.
Dynamics uses Compress and De-ess at Soft. The two mono low-vowel runs use
identical input. The fast path requires identical left and right samples in
the delay history. Its use with the built-in mic on the device remains
unconfirmed.

Measured DSP revision `4893e10c08bc755deec91c21676012de06a5323a`.
Diagnostic firmware SHA-256
`cea8bf9287d34a54a79f3082defaf77e39db0251caff35462f84f92b6b678a01`.

## v0.1.0 pitch correction

Measured on OP-XY OS 1.2.1. Each workload timed 1,500 stereo blocks of 64 samples
on a private instance of the production tuner. Percentages use the stock
580,352-cycle block budget. The timer covered tuner preparation and processing.
Stimulus generation, Aux routing and mixing, and graphics were outside the timer.

| Workload | Average | Worst observed block |
| --- | ---: | ---: |
| Off, voiced phrase | 0.009% | 0.029% |
| Smooth, voiced phrase | 2.173% | 4.613% |
| Hard, voiced phrase | 2.344% | 4.543% |
| Hard, quiet voiced phrase | 2.351% | 5.423% |
| Hard, low vowel | 2.368% | 4.572% |
| Hard, unvoiced noise | 1.263% | 3.664% |
| Hard, silence | 0.760% | 2.129% |

The heaviest average was 2.368% on a low vowel in Hard mode. Quiet voiced input
in Hard mode produced the highest observed peak, 5.423%.

The diagnostic used the combined development image with optimized Checkpoint and
a 4 MiB reservation. Its DSP sources match this release by SHA-256. The
diagnostic verified the native squared-distance result against the scalar
calculation at all 81 lags before timing. These measurements apply to the
tagged pitch-correction release.

| Input | SHA-256 |
| --- | --- |
| Diagnostic firmware | `bfcb6fea67b2341ad0f6e61f30c2ccb2cdb795322812a1fd90a091ae2c0e3fe1` |
| `extension.cpp` | `ee416b37154d95ca405a9c388930f545934a62c2dbdfac1b251d24673771b46f` |
| `tuner.hpp` | `ec75ed40d2b382c62162c04f0f3684fce1aed5750283f6e74b5e3f71be803399` |

## Harmony branch comparison

A separate paired host run compared the installed c015545 DSP with the harmony revision. Median nanoseconds per stereo block over 12 alternating runs of bench/timing.cpp on the same Mac were as follows.

| Workload | Installed | Harmony |
|---|---:|---:|
| Smooth 100% | 642.8 | 639.8 |
| Smooth 67% | 630.9 | 629.9 |
| Hard 100% | 673.3 | 671.0 |
| Hard with Choir and both dynamics | 2983.9 | 2991.9 |

These are host timings only. Hardware average and peak measurements are pending.
