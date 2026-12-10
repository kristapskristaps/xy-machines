# Testing Afterlight on an OP-XY

Checks to run on a device with a firmware that includes Afterlight, from top to bottom, in one project:
each section leaves the project ready for the next. To run only some sections, set up what their first
line says. Host tests (`python ../open-xy/sdk.py test --machine .`) don't replace these: they can't hear
the sound or see the screen.

Report a failure with the section, the line and what you saw. A photo of the screen helps.

Record the SDK commit and firmware package used for each pass.

## Setup

- Build a firmware with the machine ([building firmware](https://github.com/etcetc000/open-xy/blob/staging/docs/build.md#3-add-your-machine))
  and install it.
- Create a new project, **plain**, without Afterlight: give track 1 a stock sound of its own and save it.
  Later steps load it as a project that never had the machine.
- Create another new project, **qa**, for the pass: don't use a project you care about.
- Track 1: a stock synth, with one note on step 1 lasting a whole bar, so it sounds all the time while
  the sequencer plays. Track 15 (a send): Afterlight (Shift + track 15's key, then choose it). Turn track 1's
  send to track 15 up.
- Press play, and leave it playing unless a step says otherwise.

## Firmware basics

- [ ] The OP-XY boots, and stock engines, effects, the sequencer and project save/load work
- [ ] Afterlight is in the effect list of tracks 15 and 16 (Shift + their track keys), under its name, and in
      no other track's list

## Its page and controls

- [ ] Sweep Decay, Air, Drift and Bloom from 0 to 100 and back. The stock page shows normalized values.
- [ ] Press any encoder to switch to Size, Predelay, Width and Bass. Press again to return.
      Each row retains its own settings.
- [ ] Raise Size for a longer space. Predelay increases the gap before the reverb. Width increases
      the difference between the wet channels, and Bass admits more of the source's low end.
- [ ] Load a project saved with the four-control Afterlight. Verify its first row and confirm that
      the four new controls start at zero.
- [ ] Decay extends the tail. Air admits more high frequencies. Drift adds slow movement.
- [ ] Play isolated notes while sweeping Bloom. At the top the wet return starts later and rises
      behind the dry attack. At the bottom the wet return arrives sooner.
- [ ] Turn each encoder quickly and listen for clicks, pops or pitch jumps.
- [ ] The page while playing and while stopped, and after leaving it and coming back: nothing stale,
      missing or drawn twice
- [ ] With track 1's send at 0 the effect is silent; raising it brings the effect in smoothly
- [ ] Track 1 retains its dry attack while the send is raised
- [ ] Stop the sequencer while a note rings: the effect's tail ends naturally, with no click
- [ ] The same effect on track 16, at the same time as on track 15: each keeps its own values

## Parameter locks

- [ ] Lock each control on a step (hold the step, turn the knob): it plays on that step, and the page
      shows the lock while the step is held
- [ ] Several locks on one step, and locks on neighbouring steps: each plays as written
- [ ] Clear the locks: the control plays its own value again

## Patterns, scenes and songs

- [ ] Give the track a second pattern with different values: each pattern keeps its own
- [ ] Copy a pattern: the copy holds the same values, and changing one leaves the other alone
- [ ] Switch between the patterns while playing and while stopped: the sound and the page follow at once
- [ ] Make scenes 1 and 2 with the two patterns, and a song of scene 1 then scene 2, looping: each scene
      plays its own values from its first bar, on every pass

Then play scene 1.

## Mute

- [ ] Mute the track (hold aux and press the track's key): it's silent, with no click or tail left behind;
      unmute: it plays as before
- [ ] The same from the mixer
- [ ] Muted in scene 2 only: switching between scenes 1 and 2 mutes and unmutes it

Unmute it everywhere.

## Long tails and send levels

- [ ] Play several sustained bass and chord tracks at a high send level with Decay and Air at 100.
      Step between Bloom 0 and 100. Listen for clipping, feedback buildup and clicks.
- [ ] Set Decay, Size, Width and Bass to 100 on a stereo chord. Stop feeding the send and let the
      tail fade. Check for oscillation, clipping or a sudden cutoff.
- [ ] Replace a ringing effect with Afterlight, then feed it a single hit. The previous effect's
      audio stays silent.

## Saving and loading

- [ ] Save **qa**, power off and on, load it: the machine is there with every value as you left it, on
      each pattern
- [ ] Change a value, wait a few seconds and power off without saving: the OP-XY starts normally, and
      **qa** loads as last saved
- [ ] Load **plain**: track 1 has its own sound, nothing of **qa** shows. Load **qa** again: all back
- [ ] While playing, load **plain** and then **qa** again: nothing freezes, no stray values
- [ ] Create a new project: put Afterlight on a track; it starts at its defaults
- [ ] On a firmware without Afterlight, open **qa**: it loads, and the rest of the project plays

## CPU

- [ ] Follow [hardware profiling](https://github.com/etcetc000/open-xy/blob/staging/docs/profiling.md):
      a profiling build from committed source, every required workload collected, and the readout
      kept with the commit it measured
- [ ] Run `sdk.py profile report`: inspect both average CPU (`block_percent`) and worst observed block
      CPU (`peak_percent`), and the workload that produced the spike; a heaviest-setting average is not a peak
- [ ] Before submitting, copy the complete generated `cpu` member into the catalog entry; resolve clipped
      or invalid peaks rather than omitting them. Hardware evidence still pending means submission is not ready

## In the builder

Once the machine's catalog entry is merged and released (the beta site from `staging`, open-xy.com from
`main`; see [submitting a machine](https://github.com/etcetc000/open-xy/blob/staging/docs/catalog.md#submit-a-machine)):

- [ ] The machine list shows Afterlight as Community, with its name, maintainer and description
- [ ] Filtering by its kind (effects) lists it, and filtering by the other kinds doesn't
- [ ] Searching its name, and each of its keywords, finds it; its details panel lists its keywords, and
      clicking one lists it among that keyword's machines
- [ ] Choosing it builds a firmware that includes it, and that firmware passes
      [Firmware basics](#firmware-basics)
