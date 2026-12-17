# Auto Tune for OP-XY

Auto Tune is an [Open-XY](https://github.com/etcetc000/open-xy) extension for OS
1.2.1. It moves one sung or played note at a time toward the nearest note in
the selected key and scale at A440. It tracks roughly 70–900 Hz and preserves
both channels of the 3.5 mm input. Unpitched sounds pass through with the same
15.2 ms base delay.

## Vocal tuning

For vocals, start with Smooth at 80% in the song's key. Reduce Amount to 67% to let more vibrato through. At 100% Smooth keeps the original response time. Hard still snaps within one render block after detection.

Once a note is established, the tuner holds it across small pitch fluctuations at the boundary between two allowed notes. The margin is about 3 cents in Hard, 14 cents in Smooth at full strength and 20 cents in partial Smooth. This also stabilizes the lead note used by harmonies. Reducing Amount in Smooth slows the correction response in steps. It does not add a delay buffer. Slow response can be audible on very quick melodies.

## Try it

1. Use a firmware build that includes Auto Tune.
2. Open **Aux → 5 (External Audio) → M1**.
3. Turn the dark encoder to **mic**, **headset**, or **audio input**, then click
   it to enable monitoring. Set **Drive** and **Level** for the source.
4. Hold **Shift** for the lead page. Encoder 2 sets **Tune**. Choose Brain
   to follow the project scale, Chromatic for every semitone, or a specific key.
   Encoder 3 sets **Speed** (Smooth or Hard). Encoder 4 sets **Amount**.
5. Still holding **Shift**, tap **M1** for the backing vocals. Encoder 1 sets
   **Harmony**. Encoder 2 sets the voice **Mix**, starting at 40%.
   Encoders 3 and 4 toggle compression and de-essing. Tap M1 again to return.
6. Releasing Shift closes the menu. Both Tune and Harmony start off. For a
   single corrected voice leave Harmony off. For live chords select Keys
   and hold notes. To silence all pitch processing turn both off.

Correction covers what Aux 5 sends to the mix and FX. The sampler's raw mic
and line inputs use their own path.

## Build and check

Use an Open-XY SDK checkout that supports the second live input control page
and the paired Q15 distance helper. From the XY Machines root, run the extension
checks.

```sh
python /path/to/open-xy/sdk.py test --extension extensions/autotune
python /path/to/open-xy/sdk.py build --extension extensions/autotune --machine machines/tandem \
  --stock-os /path/to/stock-1.2.1/os.ldr --out /path/to/private/autotune-dev
```

Use your machine collection and its existing `--layout` when building for
your projects. Store stock and generated firmware outside source checkouts.
See [QA.md](QA.md) for the physical device check and [hardware measurements](CPU.md)
for the measured DSP workload and firmware identity.

The tracker normalizes the decimated input before the [YIN difference search](https://pubmed.ncbi.nlm.nih.gov/12002874/)
to preserve sensitivity at the Aux mixer's signal levels.
Two interpolated delay taps one detected period apart shift both channels
together. Fixed-point DSP and audio memory are preallocated.

## Harmony revision

With tuning active, Double adds about seven cents to the corrected lead. Thirds, Triad, Octaves and Choir take their intervals from the scale and follow the lead's remaining pitch movement. With correction off, the pitched backing voices still follow scale targets and Double follows the dry input. The old harmony fades out over at most three blocks in Hard and six in Smooth once the detector reports a distant jump or loses pitch. Detection takes additional time.

Select the song's key on Aux 5 M1 with Shift held. With Shift still held, press M1 for Harmony and Mix. Try these starting settings.

| Sound | Speed | Amount | Harmony | Mix |
|---|---|---:|---|---:|
| Light correction | Smooth | 67% | Off | 0% |
| Layered lead | Smooth | 80% | Double | 10% |
| Hard snap | Hard | 100% | Double | 20% |
| Chord stack | Hard | 100% | Triad | 40% |

Compile bench/audition.cpp as C++11 using the same include paths as bench/timing.cpp. It writes 16 seconds of mono signed 16-bit PCM at 44100 Hz to standard output. The four equal sections use a synthetic A minor vowel glide, first dry, then light correction, hard snap and the chord stack. This is a host-side demonstration. Real vocal testing is still needed.

## Stack and Lift

Select Stack or Wide on the Harmony page. Try Hard and 100% Amount with
Mix at 60%. Stack adds a fifth below, a third below and a third above.
Wide adds a lower octave, a third below and a fifth above. Choose a major
or minor key on the lead page or use Brain. With Tune Off these modes
follow Brain and leave the lead uncorrected. Missing Brain falls back to
C major for Stack and Wide. Chromatic uses fixed intervals.

- **Lift +3**, **Lift +5** and **Lift +7** raise voiced material by that many semitones at full Amount without snapping the melody to a scale. Start with Hard, 100% and Harmony off. Partial Amount interpolates the frequency ratio. Unvoiced sections pass through with the original delay. This is a pitch shift with no separate formant processing or playback speed change.

Run the audition executable with the argument stacks for six four-second sections. They are dry, Stack, Wide and the three Lift settings. The listening WAV matches levels between takes. This version still needs a device test.

## Keys

Hold Shift and tap M1. Turn encoder 1 one step from Harmony Off to Keys.
Mix starts at 40%. Use encoder 2 for more or less backing vocal.
While notes are held, Keys supplies the target notes even with Tune Off.
Speed and Amount still apply. At Mix zero only the lead is heard.

Play a chord on a synth track while singing a single steady note. Lower
the instrument volume to hear the vocal alone. The nearest held pitch
class guides the lead. Other classes add voices within six semitones of
the lead. Octaves collapse, with up to four classes in C through B order.
Release all keys to restore your lead setting. The live
input hook observes keyboard and MIDI notes, without muting the track.
Requires the live input performance setting from Open-XY #847.
