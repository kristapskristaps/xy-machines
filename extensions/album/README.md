# Album

Album records the main stereo output, including tape and master effects, to
a 44.1 kHz, 24-bit PCM WAV. Playback joins the monitor after master dynamics.
It shares the speakers and headphones with the live mix. Leave headroom when
playing along.

| Gesture | Result |
| --- | --- |
| Tap MIX | Open the usual mixer |
| Hold MIX and tap REC | Start recording or request a stop |
| Hold MIX for 300 ms | Show Album until release |
| MIX held, encoder 1 or minus/plus | Select the previous or next finished take |
| MIX held, encoder 2 | Seek in seconds |
| MIX held, encoder 3 | Set playback volume from 0 to 100%, initially 12% per boot |
| MIX held, PLAY or STOP | Play/pause or rewind to the start |

To delete a finished take, hold MIX, select the take while stopped and
hold STOP for two seconds. Keep MIX held and release STOP. The prompt
starts on **Cancel**. Check the take number and length, turn encoder 1
right to **Delete** and press PLAY. Left and right also select the choice.
STOP or releasing MIX cancels before confirmation. Deletion removes only
the selected `mix.wav` and cannot be undone. The browser selects the prior
available take, wrapping if necessary. Other takes retain their numbers.

Wait for **SAVED** before shutdown or storage access. Takes are numbered
from 0001 through 9999 in `/fat32/album/takeNNNN/mix.wav`. Each minute
uses about 15.9 MB. A take stops below 2 GiB (about 135 minutes).
An interrupted or failed write can leave `mix.part`. Album skips unfinished
files and reads only its own fixed WAV format. Recording and playback are
mutually exclusive. Stop playback before starting a recording.

## Development

Experimental extension for the Open-XY SDK branch
[`codex/album-monitor`](https://github.com/kristapskristaps/open-xy/tree/codex/album-monitor).
The SDK provides the recorder, storage worker and transport. Album supplies
the controls and display. The collection's pinned SDK does not yet include
this service.

In a compatible builder, enable **CPU**, then **Album** under Extensions.
The builder packages the controls as `album.xymod`. The loader base must
offer `recorder.stereo`. An older loader needs a firmware update first.
If Album is already built into your firmware, keep using that version or
switch to a base without the built-in panel before enabling the file.

From the companion SDK checkout, with `XY_MACHINES` set to this repository,
run `python sdk.py test --extension "$XY_MACHINES/extensions/album"`.
Use a native loader base with output slack, Aux and Multi LFO support for
device testing. See [QA](QA.md) for what still needs hardware verification.
