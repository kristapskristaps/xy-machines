# Master Vibe

With DJ Filter installed, use MIX → M2 → Shift + M2 to select DJ Filter or the original EQ. Press M3 to open Gain, Clip, Tone and Mix, then press M3 again to open Vibe. The next M3 returns to the saturator. The shared screen host uses the EQ page internally. Both processors stay active while changing views.

Vibe defaults to Off. Turn encoder 1 right for Vinyl, then Tape. Vibe processes stereo audio before the chosen M2 processor. Sample Studio adds its player later. Click any encoder to switch all four controls between the two visible rows. The light bar follows the active row. Try Press at 78% for a kick-driven dip and recovery. Warmth above 80% mixes in a little two-sample hold for audible aliasing at the top end.

| Encoder | Page 1 | Page 2 |
|---|---|---|
| 1 | Off, Vinyl, Tape | Tone darkens the top end |
| 2 | Warmth adds body and rounds loud peaks | Press adjusts linked compression |
| 3 | Motion or Wobble varies playback speed | Pops adds occasional deeper impacts. Catch drags and releases the tape |
| 4 | Dust adds fine clicks on Vinyl. Wear darkens Tape | Noise or Hiss raises the noise floor |

Tape reuses the saved Motion, Dust, Pops and Noise amounts as Wobble, Wear, Catch and Hiss. Set Catch to zero for a steady tape level. The shared stereo delay combines reel drift, roller wow and faster capstan flutter. Its three-point interpolation helps preserve treble as the delay changes. Stock compressor settings remain independent.

For a starting point, set the top row to Vinyl or Tape, 55, 31, 34. Set the second row to 52, 78, 27, 25. For a stronger effect use 59, 48, 29 and 49, 83, 50, 18.

Vinyl has three independent layers. Dust controls fine ticks. Pops adds distinct impacts that may recur more quietly one platter revolution later. Noise controls the low, gently fluctuating groove bed. On Tape, Catch adds momentary pitch drag, level loss and high-frequency loss. Wear sets the steady treble loss. Tape also has a stronger bass shelf and a level-dependent high cut before saturation.

The compressor links both channels. A bass-sensitive detector has faster initial recovery and a slower tail, with longer recovery at higher Press. Press restores up to 3 dB of attack while trimming the bass shelf to keep kicks distinct. Warmth adds a parallel sample hold above 80%.

Run python sdk.py test --extension extensions/master_vibe from the matching Open-XY checkout. Verify at low volume on hardware before using live. Check selection, both rows, bypass, project recall, clip headroom and combined operation with DJ Filter. The following OP-XY readings use an isolated effect callback with the same DSP as the full build. They exclude UI, DJ Filter and other project processing. The heaviest cases exceed the SDK’s 3.5% guidance for machine workloads. Budget extra headroom for Vinyl.

| Mode | Controls | Average | Peak |
|---|---|---|---|
| Vinyl | Defaults | 5.824% | 5.963% |
| Tape | Defaults | 3.484% | 3.578% |
| Vinyl | 95% Press | 5.965% | 6.065% |
| Tape | 95% Press | 3.619% | 3.728% |
| Vinyl | All max | 6.059% | 6.215% |
| Tape | All max | 3.709% | 3.799% |
