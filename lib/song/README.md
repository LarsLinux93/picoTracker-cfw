# lib/song: song mode

A song engine for the SEQTRAK and its text file format. Plain C++ with no
hardware code; GPL-3.0-or-later.

Scenes are made on the SEQTRAK. The SEQTRAK has no SysEx for its scenes or
song (Data List), so the picoTracker captures what the SEQTRAK plays and
chains those captures. Time runs top to bottom, as in a tracker.

## Model

- **Row** (up to 64, in playing order): a captured scene, that is the
  pattern (1-6) and mute of each of the 11 tracks and their volumes; the
  scene length in steps (1-128, 16 steps = 1 bar, at most 8 bars); a
  repeat count (1-64); and a fade per track (below).
- **Snapshot**: what the SEQTRAK plays now, plus the step count of all 6
  patterns of every track. `toRow()` makes a row of it. The length is
  detected: the longest selected pattern of the playing tracks
  (`Project Track` Pattern n Step, Data List p.135).

## Fades

Only tracks whose mute changes between neighbouring rows can fade:

- **fade in** at row r: muted in the row before, playing in row r
- **fade out** at row r: playing in row r, muted in the row after

(with loop on, the row before the first one is the last one.) Each such
track has a fade length in bars (1-16) or 0 = cut: it comes in at full
volume or stops at once. A fade moves the track volume (CC 7 on the
track's channel) between 0 and the volume captured with the row. A
fade-in track gets volume 0 just before it is unmuted; after a fade-out
the track is muted and gets its volume back. Volumes are only sent for
fades, and to undo them.

## Timing

The engine follows MIDI clock (24 ticks per quarter note, 6 per step). A
row lasts steps x 6 x repeats ticks; the first clock after Start is the
first tick of the first row. The SEQTRAK switches patterns as soon as it
gets a Pattern Select (hardware check H5), so the next row's scene goes out
`lead` ticks (default 1) before the row starts. Only what differs from what
the engine sent before goes out, and everything again after each Start.

- Pattern Select: parameter change `30 5p 0F` (Data List, Project Track).
- Mute: CC 23 on the track's channel, 0 or 127 (User Guide 18.3).
- Volume: CC 7 on the track's channel (User Guide 18.3).

`cue(row)` jumps there when the current pass of the scene ends (or starts
there when stopped). At the end of the song it loops, or stops and holds
the last scene.

## File format

Plain text, one item per line, `#` starts a comment.

```
seqtrak-song 2
lead 1 loop 1
row 11111111111 00000001111 steps 16 rep 4 vol 100,100,100,100,100,100,100,100,100,100,100 in 0,0,0,0,0,0,0,0,0,0,0 out 0,0,0,0,0,0,0,0,0,0,0
```

After `row`: the patterns of tracks 1-11 (1-6), their mutes (1 = muted),
then the length in steps, repeats, captured volumes, and fade-in and
fade-out bars per track. Files of the earlier format (`seqtrak-song 1`)
are not read.

## Tests

```sh
lib/song/test/run.sh
```

They check length detection, inserting/moving/removing rows, which tracks
can fade, scene timing (lead before the row starts), looping, stopping at
the end, cueing, fades in and out (and giving the volume back), and that a
song survives a write and read unchanged.
