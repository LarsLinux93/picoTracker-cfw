# lib/midifx: MIDI effects and router

MIDI effects ported from [midipal](https://github.com/pichenettes/midipal)
(Emilie Gillet, 2011), and a router that sends MIDI between ports through
chains of them. Plain C++ with no hardware code, so it builds on a PC for the
tests and could be reused in other projects under the same licence.

**Licence: GPL-3.0-or-later** ([COPYING](COPYING)). It uses `lib/modgen`,
whose ported files are MIT. Every ported file keeps
midipal's copyright notice and says what changed. See
[LICENSING.md](../../LICENSING.md) for what this means for the firmware.

## Effects

| Effect | From midipal | What it does | Needs clock |
|---|---|---|---|
| `Arpeggiator` | `apps/arpeggiator.cc` | Up, down, up and down, random, as played, chord. 1-4 octaves, 22 rhythm patterns, pattern length, step and note length, latch, hold pedal | yes |
| `Delay` | `apps/delay.cc` | Tempo-synced note echoes: 0-32 repeats, velocity decay, transposition per repeat, "doppler" (each repeat sooner or later) | yes |
| `ScaleProcessor` | `apps/scale_processor.cc` | Moves notes onto one of 25 scales, transposes, adds a second voice at an interval and a third that follows the melody (mirror, alternate, track, random) | no |
| `ChordMemory` | `apps/chord_memory.cc` | Each note plays a recorded chord, moved to that note | no |

Helpers ported as well: `NoteStack` (`note_stack.cc`), `EventScheduler`
(`event_scheduler.cc`), `Transpose`/`Constraint` and the scale tables
(`notes.cc`, `resources/lookup_tables.py`).

What changed in the port:
- Each midipal app was a static singleton. Each effect is now a class, so
  several can run at once.
- midipal's channel setting, internal clock, tempo and groove are gone. The
  router chooses channels, and the app supplies the clock.
- Settings are `Effect` parameters (name, range, labels). A menu can edit any
  effect, and a preset can store it as a list of numbers.

## CC modulators (`modulators.h`, our own code)

`LfoMod`, `EnvMod`, `ChaosMod`, `BallsMod` and `FadeMod` wrap the sources in
[lib/modgen](../modgen/README.md) as effects that send control changes on
each clock tick. They share six parameters (CC, Ch, Min, Max, Outs, Next),
send a CC only when its 7-bit value changes, pass all messages through and
use incoming notes as a gate or trigger. See the app's README for the
settings of each.

## Note generators (`generators.h`, our own code)

`TuringGen`, `EuclidGen`, `AsrGen`, `TriadGen` and `ByteBeatGen` play notes
on the clock from the cores in lib/modgen. They share five parameters (Ch,
Step, Gate %, Velo, Thru), place melodies on midipal's scales with
`Constraint`, and release their own notes after the gate time, on stop and
on reset.

## Effect interface (`effect.h`)

- `process(msg, out)`: gets every channel message routed to the effect, and
  forwards what it doesn't handle.
- `tick(out)`: MIDI clock, 24 per quarter note, called only while the
  transport runs.
- `start`, `stop`, `reset`.
- `numParams`, `paramInfo`, `get`, `set`, `format`: the effect's parameters.

## Router (`router.h`)

The router has up to 8 routes. Each route has a source (port and channel,
or any channel), a destination (port and channel, or the same channel) and
up to 4 effects in a chain. Some examples:

```
TRS in, any ch -> [Scale, Arpeggio] -> SEQTRAK ch 9   keyboard into SYNTH 2
SEQTRAK ch 8   -> [Delay]           -> SEQTRAK ch 9   SYNTH 1 echoed on SYNTH 2
SEQTRAK ch 10  -> []                -> TRS ch 1       DX track on an external synth
```

- Each route tracks which notes it has sent. Stopping the transport, editing
  a route or removing an effect releases those notes, so no note hangs.
- A message that matches no route is dropped.

## Tests

```sh
lib/midifx/test/run.sh
```

The tests cover routing and channel filters, arpeggiator timing and
direction, delay timing and velocity, the scale processor (every note lands
on the scale), chord memory and recording, chaining, releasing notes, and
the modulators (range, outputs on channels or CCs, envelope gating, fades)
and the note generators (timing, loops, scales, canon taps, chords).
