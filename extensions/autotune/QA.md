# Auto Tune device check

Record the SDK and extension revisions, firmware SHA-256, source and settings.
Use headphones for the microphone check.

1. Open a test project with an instrument pattern playing. With Aux 5 monitoring
   off, check that the pattern sounds normal.
2. On Aux 5 M1, select the mic and click the dark encoder. Sing a steady note
   slightly sharp and then flat. Listen for both to settle on the nearest
   chromatic pitch. Check a phrase with consonants and silence.
3. Select the 3.5 mm audio input. Monitor a 432 Hz tone and check for 440 Hz,
   then a 451 Hz tone and check for 440 Hz. Play left-only and right-only tones
   to check channel routing.
4. Hold Shift on Aux 5 M1. Check Tilt Mic, Tune, Speed and Amount in encoder
   order. Choose C major, Hard and 100%. A 313 Hz line tone should move to
   E4 (329.6 Hz). Turn Tune to Off or Amount to 0% for an immediate A/B.
   Set Brain to C major, then choose Auto and compare it with manual C major.
   Release Shift and check that the normal encoder actions return.
5. Select the headset mic and repeat the vocal check. Toggle monitoring off
   and back on, then switch between the three analog sources.
   Check for clicks and any replay of sound from the previous source.
6. Raise the Aux 5 FX send on M3 and verify the corrected note reaches the FX.
   Check that the instrument pattern's pitch stays the same.
7. With monitoring disabled, sample the line input from the stock sampler.
   Verify that a 432 Hz input remains at 432 Hz in the raw recording.
8. Run the test with a busy project playing and check for audio dropouts.
   Record device CPU measurements separately if diagnostic support is available.
9. Hold Shift on Aux 5 M1 and press M1. Check Harmony, Mix, Compress and
   De-ess in encoder order. Press M1 again to return to Tune and Tilt Mic.
   Release Shift on the effects page, then hold it again to check that the
   overlay opens on Tune and Tilt Mic.
10. With Brain in C major, set Third Up and Mix to 20%. Sing D and E to
    check the harmony moves from F to G. Try Third Down and Double. Check
    the lead stays clear on breaths and consonants and that a source change
    clears the previous voice. Repeat with Tune Off.
    Try Thirds, Triad, Octaves and Choir with higher Mix. On C4, Choir
    should add C3, E4 and G4. Confirm Hard tuning still snaps quickly when
    moving across notes and that the transitions sound clean.
11. Turn harmony off and compare the two dynamics controls independently
    on quiet vowels, loud vowels and sibilants. Then use both together with
    Hard tuning and harmony while a busy project plays. Time the complete
    vocal chain on the device.

12. In Chromatic, sing A4 and slowly approach the midpoint to Bb4. Check for chatter on slight vibrato and deliberate movement to Bb4. Repeat downward and after silence. Compare Smooth 67%, 80%, 100% and Hard. Repeat with Third Up enabled and switch keys while holding the note.

## Harmony branch checks

- With A minor and Hard 100%, compare Double at 20% against the solo voice on a sustained flat A. Listen for a tight double. Reduce correction to Smooth 67% and check for natural pitch movement.
- Compare Third Up and Triad as the lead moves from A to B and C. Change key on a held note and check that the intervals update.
- Alternate low and high notes, consonants and short pauses. Check for stale harmony, clicks or delayed lead recovery. Switch through each harmony while singing.
- Measure worst-case CPU on the device with Hard, Choir, Compress and De-ess while a busy project plays.

## Stack and Lift

- With Brain set to C major, try Stack and Wide at 60% Mix, Hard and full Amount. Sing C, D and E. Compare the scale-aware backing notes, then switch to minor. Check for clean attacks and release on stops and breaths. Confirm Mix zero removes the backing.
- Speak and sing with Harmony off at Lift +3, +5 and +7. Try lower register phrases, plosives and sibilants. Check stereo input, direction of shift, switching to Off and returning to Brain.
- Profile each four-voice stack at full Mix with both dynamics processors on while a busy project plays. Check average and peak on the device.

- [ ] In Keys, sing C while holding C E G B. Check harmony at Mix 60%, lead alone at 0%.
- [ ] Change to C Eb G Bb, release individual notes, then all. Listen for clicks or stuck notes.
- [ ] Repeat via MIDI and with octave duplicates. Check release back to Off, Brain, manual and Lift, then switch to Wide.
