# SEQTRAK app

The picoTracker as a companion for the Yamaha SEQTRAK. The SEQTRAK is the
USB host; the picoTracker is a USB MIDI device plugged into it.

Pages:
- **Monitor** (step 1 of the plan): shows what the SEQTRAK sends and has a
  few test actions. It answers the hardware questions H1-H6.
- **MIDI FX** (feature 3, first part): a MIDI router between the SEQTRAK and
  TRS MIDI in/out, with midipal's arpeggiator, delay, scale processor and
  chord memory on each route, plus CC modulators for automation: LFO,
  envelope, chaos, bouncing balls and fades, and note generators: Turing
  machine, Euclid, ASR, Triads and Bytebeat (all from Ornament & Crime).
- **Song** (feature 4): rows of scenes (patterns, mutes, solo) with bars,
  repeats and 4 automation lanes that jump or fade; songs on the SD card.

All SEQTRAK knowledge comes from the official Data List and User Guide, through the
[seqtrak-editor](https://github.com/LarsLinux93/seqtrak-editor) spec.

## Build and flash

It builds with the rest of this repo (see the main README):
`build/apps/seqtrak/seqtrak.uf2`. In VS Code, **Compile Project** builds it.
Flash it like the hardware test: **Firmware update** in the menu, then copy
the `.uf2` to the `RPI-RP2` drive.

## Monitor screen

```
SEQTRAK v1.3  SysEx in: yes        identity reply, SysEx seen
PLAY 120.0 bpm   3.2.1             transport from the SEQTRAK's clock
--------------------------------
  1 KICK      12 C-4  P- kicks04   notes received, last note,
 ...                               pattern (P), mute (M) or solo (S),
> 8 SYNTH 1   40 E-4  P2M lead03   sound name read from the SEQTRAK
 ...
--------------------------------
< CC  1 102=64                     log: CC, PC, SysEx, what we sent (>),
> T8 pattern 2 @3.2.1              TRS MIDI in (T<, blue)
```

A track row lights up green for a moment on every note that arrives. The
pattern (P) and mute (M) columns follow what we sent, and also every
Pattern Select or Mute change the SEQTRAK reports (`< PRM 30 5p 0F/29`).
The solo track shows `S` in place of the mute column; it follows the
project's Solo Track parameter (`30 40 68`, 0 = off, 1-11 = track).
When reading sound names, a block with a bad checksum is logged with its
address, and a sound without a name block shows `(no name)`.

| Keys | What it does |
|---|---|
| UP / DOWN | select a track |
| LEFT / RIGHT | Pattern Select -/+ for the track (SysEx parameter change `30 5p 0F`) |
| ENTER (hold) | play C-4 on the track's channel |
| ALT+ENTER | mute on/off for the track (CC23) |
| EDIT | read the track's sound name (whole-sound dump request) |
| ALT+EDIT | read all 11 sound names |
| PLAY | send START and MIDI clock at 120 BPM; again sends STOP |
| ALT+LEFT | ask the SEQTRAK for Pattern Select and Mute of all 11 tracks and the Solo Track (parameter requests `30 5p 0F`, `30 5p 29` and `30 40 68`) |
| ALT+UP | identity request (also sent once when the SEQTRAK connects) |
| ALT+DOWN | turn on **USB MIDI Transmit System Exclusive** on the SEQTRAK (System `00 00 10` = On) |
| NAV+LEFT | back to the menu |

Every log line is also printed on the debug UART.

**ALT+DOWN changes a setting on the SEQTRAK.** It is off from the factory
(Data List p.123), and without it the SEQTRAK sends no SysEx, so no identity
reply and no sound names. The browser editor needs it too. The SEQTRAK app
can turn it off again.

## Hardware test checklist

Please note what you see for each step. Steps 1-2 are needed before any of
the others make sense.

1. **H1, connection.** Plug the picoTracker into the SEQTRAK. Open
   **Monitor**. Does the status line leave "No USB host"?
2. **SysEx.** Press ALT+DOWN. Does `< identity: SEQTRAK v1.x` appear? Then
   press ALT+EDIT. Do all 11 sound names appear, with `0 bad sum` in the log?
3. **H2, notes out.** Press play on the SEQTRAK. Do the track rows count
   notes? Which tracks? Do drum tracks show too, or only synth tracks? Does
   the transport line show PLAY and the SEQTRAK's tempo?
4. **H3, muted tracks.** Mute a playing track on the SEQTRAK itself. Does its
   row keep counting? Then turn that track's volume all the way down. Does it
   count then? Also try ALT+ENTER on a playing track: does the SEQTRAK mute
   it, and does its row stop counting?
5. **H4, notes in.** Select SYNTH 2 (track 9) while its pattern plays. Hold
   ENTER: do you hear C-4 on top of the pattern? Arm Record on the SEQTRAK and
   hold ENTER again: is the note recorded into the pattern?
6. **H5, pattern switch.** While playing, press RIGHT on a track. The log
   shows the bar.beat.step when it was sent. Does the SEQTRAK switch at once,
   or at the end of the bar or pattern? Does the SEQTRAK log a `< PRM` echo?
   Also change a pattern on the SEQTRAK itself: does a `< PRM 30 5p 0F` line
   appear?
7. **H6, clock master.** Stop the SEQTRAK. Press PLAY on the picoTracker. Does
   the SEQTRAK start and follow 120 BPM? Press PLAY again: does it stop?
8. **Extra.** Turn a few knobs on the SEQTRAK (volume, filter, master effect).
   Which CCs appear in the log? Plug a keyboard into TRS MIDI in: do its
   notes appear as blue `T<` lines?

### Results (Chris, 2026-12-17)

| # | Result |
|---|---|
| H1 | Detected. Names and checksums fine, except: sampler has bad checksums, drum kits and sampler show no name |
| H2 | Notes arrive from all 11 tracks; tempo and play/stop arrive |
| H3 | Muted tracks send no notes; tracks at volume 0 do. CC23 mute works |
| H4 | Notes sent to a track play and are recorded in Record mode |
| H5 | Pattern Select switches at once, without an echo. A pattern change on the SEQTRAK sends `PRM 30 5p 0F` |
| H6 | The picoTracker can be the clock master |
| Extra | Panel CCs are logged; TRS input works |

### Follow-up checks (firmware 0.3)

9. Press ALT+LEFT. Do `< PRM 30 5p 0F` and `30 5p 29` lines come back for
   all tracks, and do the P and M columns fill in?
10. Mute and unmute a track on the SEQTRAK itself. Does a `< PRM 30 5p 29`
    line appear, and does the M column follow?
11. Select the sampler track and a drum track that shows no name. Press
    EDIT. Which addresses does the log show for `bad sum`, `> 256 bytes` or
    `no name block`?

Results (Chris, 2026-12-17, firmware 0.3): 9 and 10 work as expected.
11: the drum kit and sampler tracks read with no bad sums now, but the name
stays empty. That matches the browser editor's finding that a drum kit's
name block is empty; where the SEQTRAK keeps kit and sampler names is not
in the Data List.

### Follow-up check (firmware 0.4)

12. Press ALT+LEFT with a track soloed on the SEQTRAK. Does a
    `< PRM 30 40 68` line come back and does that track show `S`? Then
    solo another track on the SEQTRAK: does `S` move without ALT+LEFT?

Sending clock here jitters by a few milliseconds, because it runs in the
main loop. That is fine for the test; the real MIDI engine will run on the
second core.

## MIDI FX page

The page has three levels. ALT always goes back one level.

1. **Routes.** The top row is the clock. Below it are 4 routes, all off at
   first.
   - Clock row: ENTER switches between the SEQTRAK's clock and the
     picoTracker's own clock. With its own clock, LEFT/RIGHT set the tempo
     (hold ALT for steps of 10) and PLAY starts or stops it. EDIT turns
     sending that clock to the SEQTRAK on or off (`>SEQ`, on by default).
   - Route rows: ENTER edits the route, EDIT turns it on or off.
   - A route reads `1 ON  TRS * >SEQ 9  Arp`: from TRS, any channel
     (`*`), to the SEQTRAK on channel 9 (SYNTH 2), through the
     arpeggiator. `=` means the same channel it came in on.
2. **Route.** Set on/off, from (SEQTRAK or TRS in) and channel, to (SEQTRAK
   or TRS out) and channel, and up to 4 effects in order. LEFT/RIGHT change
   the selected field. ENTER on an effect opens its settings.
3. **Effect.** UP/DOWN pick a setting, LEFT/RIGHT change it.

The four starting routes:

| # | From | To | Effects |
|---|---|---|---|
| 1 | TRS in, any channel | SEQTRAK ch 9 (SYNTH 2) | none |
| 2 | SEQTRAK ch 8 (SYNTH 1) | SEQTRAK ch 9 (SYNTH 2) | Arpeggio |
| 3 | SEQTRAK ch 10 (DX) | TRS out ch 1 | none |
| 4 | TRS in, any channel | TRS out, same channel | none |

### Modulators

Five more effect types send control changes instead of changing notes. They
run on the clock (24 ticks per quarter note) and send a CC only when its
value changes. Notes pass through them, so they can sit in a chain after
other effects, and notes can trigger them.

| Type | What it does | Main settings |
|---|---|---|
| LFO | Four-output wavetable LFO (O_C "Quadraturia") | Cycle 1/16 to 16 bars, Shape (17 waves morphed), ShpSprd, Phase (spread between outputs), Couple, Rate B/C/D (multiples of A), Retrig on note |
| Envelope | Multistage envelope (O_C "Piqued"), gated by incoming notes | Mode ADSR / AD / AR / Loop, Attack, Decay, Release (0 to 16 bars), Sustain, a shape per segment (11 shapes) |
| Chaos | Lorenz and Rössler attractors (O_C "Lorenz") | Speed, Rho/c, which signal goes to each output, Reset off / on start / on note |
| Balls | Bouncing ball (O_C "Dialectic Ping Pong"), thrown on start and by each note | Gravity, Bounce, Height, Throw, Repeat after n bounces |
| Fade | One ramp from Min to Max | Length, Shape, Once / PingPong / Loop, Trigger on start / note / both |

Every modulator starts with the same six settings: **CC** number, **Ch**
(channel), **Min** and **Max** (Min above Max turns it upside down), **Outs**
(1-4 outputs) and **Next** (outputs go to Ch, Ch+1, ... or to CC, CC+1, ...).
Under the settings, `sent` shows the value last sent on each output.

Some SEQTRAK CCs to try (User Guide 18.3): 7 volume of a track (channel =
track), 102-106 master effects on channel 1, 107-109 single effect,
110-115 reverb and delay. Example: route TRS in, any channel -> SEQTRAK,
**same** channel, with an LFO on CC 7, Ch 8, Outs 3, Next Ch+1, Phase 30:
the volumes of SYNTH 1, SYNTH 2 and DX swell in turn. The route's "to"
channel, if set, overrides the modulator's channel, so set it to `=` when
outputs go to several channels. A route with only modulators needs no
input; it runs whenever the clock runs.

### Note generators

Five effect types play notes on the clock. Put one on a route whose "to"
is the SEQTRAK track that should play them, or `=` with the generator's
own channel.

| Type | What it does | Main settings |
|---|---|---|
| Turing | A looping shift register; each step may flip a bit, so the melody repeats with changes (O_C "Turing machine") | Length 3-32 steps, Chance (0 = locked loop, 127 = always new), Rhythm (every step, or only when bit 1 / bits 1-2 are set), Low, Range, Root, Scale |
| Euclid | Beats spread evenly over Steps, on one note: drums | Steps 1-32, Beats, Rotate, Note (36 = C1), Accent on the first beat |
| ASR | Analog shift register (O_C "CopierMaschine"): each step samples the last incoming note (or an internal Turing machine) and plays it back later on up to 4 voices, as a canon | Index (steps between voices), Spacing, Freeze + Hold (loop the last n notes), Transp, Outs, Next (Ch+1 or a chord on one channel), Root, Scale |
| Triads | A chord moved each step by a neo-Riemannian transform (O_C "Harrington 1200") | Root, Start major/minor, T1-T4 (a 4-step cycle of -, P, L, R, N, S, H or Random), Invert, Follow (an incoming note sets the root), Bass |
| Bytebeat | 16 one-line 8-bit equations of a counter, read as a melody | Equation, P0-P2, Stride (how far the counter moves per step), Loop 4-64 steps, Rest (low values are rests), Low, Range, Root, Scale |

Every generator starts with **Ch** (output channel), **Step** (note length
grid, 1/16 by default), **Gate %**, **Velo** and **Thru** (whether incoming
notes also pass on; off by default, so an ASR or Triads route can listen to
a track without doubling it).

Example: SEQTRAK ch 8 (SYNTH 1) -> SEQTRAK `=`, ASR with Ch 9, Outs 2,
Index 3: SYNTH 2 and DX echo SYNTH 1's melody, 4 and 9 sixteenths later.

The arpeggiator and delay need a running clock: the SEQTRAK playing, or the
picoTracker's own clock. Scale and chord work without one. Stopping the
clock or changing a route releases every note the route has sent.

### Testing without the SEQTRAK

With a keyboard on TRS MIDI in and a synth on TRS MIDI out:

1. MIDI FX: select the clock row, press ENTER for `own`, then PLAY.
2. Open route 4, turn it on, set Effect 1 to Arpeggio and Effect 2 to
   Delay. Hold a chord on the keyboard.
3. Try Scale (Voice 2 = Mirror) and Chord (Record On, play a chord,
   Record Off).

## Song page

Song mode, tracker style: time runs top to bottom. Scenes are made on the
SEQTRAK; the picoTracker captures them and chains them. The engine and
file format are described in [lib/song](../../lib/song/README.md).

```
 PLAY row 2/5  x1/2                 position
 Settings, file 01                  ENTER: settings and Save/Load
 ## 1 2 3 4 5 6 7 8 9 A B LEN RP
 01 1 1 . . . . . 1 . . . 1    4    pattern per track, . = muted
>02 1 1 2 2 . . . 1 1 . . 2    2    > playing, * cued
LIV 1 1 2 2 3 . . 1 1 . . 2         what the SEQTRAK plays now
```

LEN is the scene length in bars (`1:8` = 1 bar and 8 steps), detected from
the longest selected pattern of the playing tracks when the scene is
captured. RP is the number of repeats.

| Keys | Song screen |
|---|---|
| UP / DOWN | pick a row, the LIVE line, or the settings line at the top |
| ENTER on LIVE | capture the SEQTRAK's scene as a new last row |
| ENTER on a row | the row screen |
| EDIT+ENTER on a row | capture the LIVE scene and insert it above the row |
| LEFT / RIGHT | the row's repeats |
| EDIT+UP / DOWN | move the row up or down |
| EDIT+RIGHT / EDIT+LEFT | copy the row below it / delete the row |
| ALT+ENTER | cue the row: jump when the current pass ends, or start there |
| PLAY | start or stop the own clock |

**Row screen**: the scene (ENTER sends it to the SEQTRAK now,
EDIT+ENTER replaces it with the LIVE scene), repeats, length (LEFT/RIGHT
one step, with EDIT one bar), and the fades. Only the tracks that come in
(muted in the row before) or go out (muted in the row after) are listed,
each with a fade length in bars or `cut` (the default: full volume at
once, as the SEQTRAK does). ALT goes back.

**Settings**: lead ticks, loop or stop at the end, own clock to the
SEQTRAK, and the file: ENTER on Save or Load (`/seqtrak/songs/song01.txt`
to `song16.txt` on the SD card).

Capturing reads 9 values of each track from the SEQTRAK (pattern, mute,
volume and the step count of its 6 patterns), which takes about half a
second. SysEx transmit must be on (Monitor page, ALT+DOWN). While the page
is open, LIVE is read again every second.

The song runs on the same transport as the MIDI FX page: the SEQTRAK's
clock, or the picoTracker's own clock (MIDI FX page, clock row). With the
own clock, the picoTracker also sends clock, start and stop to the SEQTRAK
(EDIT on the clock row, or the Song settings, turns that off).

### Hardware checks (firmware 0.8)

These replace checks 13-17 of firmware 0.6 (S for song).

S1. Own clock, clock to SEQ on: capture a scene, press PLAY. Does the
    SEQTRAK start and follow the tempo?
S2. Does LIVE follow when you change a pattern or mute a track on the
    SEQTRAK (within a second)?
S3. Set one track's pattern to 32 steps and capture. Does LEN show 2? With
    that track muted, does it show the length of the others? (This also
    tells us whether Pattern n Step is per pattern as the Data List says,
    or affected by Pattern Select Mode.)
S4. Two rows of 1 bar with different patterns. Does the SEQTRAK switch
    exactly when the row starts? If it is a step late or early, try Lead
    0, 2 or 3 in the settings.
S5. Row 1 with SYNTH 1 muted, row 2 with it playing: does row 2 list
    SYNTH 1 under Fade in? Set 2 bars: does it fade in smoothly, and come
    back at its captured volume?
S6. Save to file 1, power off, Load file 1. Is the song back?

## Sound page (patch editor, step 1)

A debug view for the patch editor. It reads one track's whole sound from
the SEQTRAK and lists every value, block by block, with the names and
units from the seqtrak-editor spec. It is there to check the parameter
tables on hardware before the real editor screens are built.

| Keys | What they do |
|---|---|
| ALT+LEFT/RIGHT | pick the track (starts on SYNTH 1) |
| ENTER | read the track's sound (whole-sound dump request) |
| LEFT/RIGHT | previous / next block: Name, General, Insertion A/B, LFO, Arpeggiator, Element 1-8 osc and filter, DX common, Operator 1-4 |
| UP/DOWN | pick a value |
| EDIT+LEFT/RIGHT | change the value by 1 and send it at once |
| EDIT+UP/DOWN | change it by 10 |

Row 3 counts the blocks received against the blocks the spec lists for
that track. A block that has not arrived shows its init values and the
word `init`. Values show as the Data List gives them: wave names, effect
types, LFO destinations, arpeggio templates, EQ frequencies in Hz, and the
effect parameters under their own names for the current effect type
(Reverb Time `2.5s`, Dry/Wet `D=W`). An effect parameter the type doesn't
use shows `-` and can't be changed. Still shown as raw numbers, because
the Data List gives no unit for them: AWM2 EG and LFO times, DX EG rates
and levels, and 8 effect parameters without a value table (LP-HP FILTER
cutoff and resonance, BIT CRUSHER sample rates, BEAT REPEAT play speed,
noise gate attack/release, 2 Band EQ Q).

SysEx transmit must be on (Monitor page, ALT+DOWN).

### Hardware checks (firmware 0.7)

18. Sound page, SYNTH 1, ENTER. Does row 3 reach 22/22 with bad 0, and
    is the sound name right?
19. Step through the blocks. Do a few values match what the SEQTRAK or the
    browser editor shows for that sound (Element 1 level, cutoff, pan)?
20. EDIT+RIGHT on Element 1 Filter Cutoff Frequency, a few times. Does the
    sound get brighter as you play it?
21. DX track (Track 10), ENTER. Does row 3 reach 11/11? Do the operator
    levels look right?
22. A drum track (KICK) and the SAMPLER track: how many blocks arrive?
    (The SAMPLER has 7 elements, so 20/22 there would be expected.)

## Licence

This app and our libraries are GPL-3.0-or-later. `lib/modgen` holds MIT
files from Ornament & Crime, which keep their notice. See [LICENSING.md](../../LICENSING.md).

## Layout

```
apps/seqtrak/
  main.cpp           menu
  monitor_page.cpp   the monitor
  help_page.cpp      key reference
  fx_page.cpp        MIDI FX: clock, routes, effect settings
  song_page.cpp      Song: rows, scenes, lanes, settings, files
  song_state.cpp     the song, its engine on the hub's transport, SD files
  sound_page.cpp     Sound: read a track's sound, list and send every value
  midi_hub.cpp       reads USB and TRS on every page, feeds the router
lib/seqtrak/         SEQTRAK SysEx library (portable C++, no hardware)
  params_gen.cpp     sound parameter tables, generated by tools/gen_params.py
  tables_gen.cpp     wave, effect and other name tables (same generator)
  sound_image.cpp    one track's sound in memory
  test/run.sh        unit tests on a PC
lib/modgen/          modulation sources and note generator cores (from O_C)
  test/run.sh        unit tests on a PC
lib/midifx/          midipal effects, CC modulators, note generators, router
  test/run.sh        unit tests on a PC
lib/song/            song mode engine and file format
  test/run.sh        unit tests on a PC
```
