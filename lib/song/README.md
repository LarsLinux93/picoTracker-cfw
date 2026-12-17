# lib/song: song mode

A song engine for the SEQTRAK and its text file format. Plain C++ with no
hardware code; GPL-3.0-or-later.

## Model

- **Scene** (16): for each of the 11 tracks a pattern (1-6) and mute
  (on/off), and the solo track. Any of them can be `-`: left as it is.
  The SEQTRAK has no SysEx for its own scenes (Data List), so these are our
  own. A new song starts with scene n = pattern n on every track (n = 1-6).
- **Row** (up to 64): a scene, a length in bars (1-64), a repeat count
  (1-16) and, for each of the 4 automation lanes, `from`, `to` and a shape.
  The lane moves from `from` to `to` over the whole row (all repeats).
  `from` = `-` carries on from where the lane is; `to` = `-` holds `from`
  (a jump at the start of the row, "pattern-locked"); both `-` leave the
  lane alone.
- **Lane** (4): a target, either a CC on a channel (e.g. CC 102-115 for the
  SEQTRAK's effects, User Guide 18.3) or a track's volume (CC 7 on the
  track's channel).

## Timing

The engine follows MIDI clock (24 ticks per quarter note, `beatsPerBar`
quarter notes per bar). The first clock after Start is beat 1 of the first
row. The SEQTRAK switches patterns as soon as it gets a Pattern Select
(hardware check H5), so the next row's scene goes out `lead` ticks
(default 1) before the bar line. A scene only sends what differs from what
the engine sent before, and everything again after each Start.

- Pattern Select: parameter change `30 5p 0F` (Data List, Project Track).
- Mute: CC 23 on the track's channel, 0 or 127 (User Guide 18.3).
- Solo: parameter change `30 40 68` (Data List, Project Common).
- Lanes: one CC whenever its 7-bit value changes.

`cue(row)` jumps at the next bar line (or starts there when stopped).
At the end of the song it loops, or stops and holds the last values.

## File format

Plain text, one item per line, `#` starts a comment. `-` = keep.

```
seqtrak-song 1
bar 4 lead 1 loop 1                 beats per bar, lead ticks, loop 0/1
lane 1 cc 1 102                     lane, off|cc|vol, channel 1-16, CC
lane 2 vol 8 102                    lane 2: SYNTH 1's volume (CC 7)
scene 1 pat 1 1 1 1 1 1 1 1 1 1 1 mute - - - - - - - - - - - solo -
scene 2 pat 2 2 2 - - - - 2 2 2 2 mute 0 0 0 1 1 - - - - - - solo -
row 1 scene 1 bars 4 rep 2 l1 0 127 0 l2 100 - 0 l3 - - 0 l4 - - 0
row 2 scene 2 bars 8 rep 1 l1 - 40 1 l2 - - 0 l3 - - 0 l4 - - 0
```

Lane shapes are the envelope shapes of lib/modgen (0 linear, 1 expo, 2
quartic, 3 sine, ...). Patterns in the file count from 1.

## Tests

```sh
lib/song/test/run.sh
```

They check scene timing (lead before the bar line, no double send),
looping, stopping at the end, cueing, lane fades and jumps, mute and solo
messages, and that a song survives a write and read unchanged.
