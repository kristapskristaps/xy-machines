# Album checks

The host test checks transport and encoder assignments, drawing bounds
for every phase, and the hidden idle badge. The companion SDK tests
the worker, board messages, PCM conversion, playback and damaged takes.

A development build on OP-XY 1.2.1 recorded a stereo take and replayed it
cleanly through the built-in speaker. Encoder 3 controlled playback level.
That test used a built-in panel. On a personal loader, the module also passed
a stopped-take deletion test using remote key events. STOP cancelled the
prompt without deleting the take. Confirming Delete with PLAY removed the
selected WAV and selected the preceding take. Both earlier WAVs matched
their original checksums after restart. Encoder selection was host-tested.
Repeat the following device pass on the candidate loader before release.

- Start with CPU enabled and no built-in recorder. Check normal MIX and REC
  behavior with the file disabled. Enable the file, restart and verify the
  loader reports Album active. Repeat with it disabled after testing.

- Check a short MIX tap, an unused hold, REC with and without MIX, and
  releases in both orders. Verify normal transport and mixer operation.
- Capture tape, master FX and a stereo source. Wait for SAVED. Check the
  file length, channels and peak levels. Restart and select the take again.
- Browse multiple takes across missing numbers. Seek near both ends, pause,
  resume, stop and play to the end. Confirm that unfinished takes are skipped.
- At low output volume check speakers and headphones. Check mute and
  gradual gain changes while playing along. Confirm the capture level stays fixed.
- With a disposable take, check short STOP, cancel with STOP and MIX release,
  and confirm with PLAY after selecting Delete. Check the previous take,
  unchanged adjacent WAVs and the empty browser after deleting the last take.
- Exercise limited storage and interrupted writes on a test device. Check
  that earlier takes survive and errors never report SAVED.
- Profile idle, capture and playback under load on the exact candidate.
  Record average block and peak percentages and check for missed blocks.
