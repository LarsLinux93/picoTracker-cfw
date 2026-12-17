# SEQTRAK app

The picoTracker as a companion for the Yamaha SEQTRAK. The SEQTRAK is the
USB host; the picoTracker is a USB MIDI device plugged into it.

Pages:
- **Monitor** (step 1 of the plan): shows what the SEQTRAK sends and has a
  few test actions. It answers the hardware questions H1-H6.
- **MIDI FX** (feature 3, first part): a MIDI router between the SEQTRAK and
  TRS MIDI in/out, with midipal's arpeggiator, delay, scale processor and
  chord memory on each route. All SEQTRAK knowledge comes from the official
Data List and User Guide, through the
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
 ...                               pattern we sent (P), mute we sent (M),
> 8 SYNTH 1   40 E-4  P2M lead03   sound name read from the SEQTRAK
 ...
--------------------------------
< CC  1 102=64                     log: CC, PC, SysEx, what we sent (>),
> T8 pattern 2 @3.2.1              TRS MIDI in (T<, blue)
```

A track row lights up green for a moment on every note that arrives. The
pattern (P) and mute (M) columns follow what we sent, and also every
Pattern Select or Mute change the SEQTRAK reports (`< PRM 30 5p 0F/29`).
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
| ALT+LEFT | ask the SEQTRAK for Pattern Select and Mute of all 11 tracks (parameter requests `30 5p 0F` and `30 5p 29`) |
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

Sending clock here jitters by a few milliseconds, because it runs in the
main loop. That is fine for the test; the real MIDI engine will run on the
second core.

## MIDI FX page

The page has three levels. ALT always goes back one level.

1. **Routes.** The top row is the clock. Below it are 4 routes, all off at
   first.
   - Clock row: ENTER switches between the SEQTRAK's clock and the
     picoTracker's own clock. With its own clock, LEFT/RIGHT set the tempo
     (hold ALT for steps of 10) and PLAY starts or stops it. The SEQTRAK
     doesn't get that clock; it only drives the effects.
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

## Licence

This app links `lib/midifx` (midipal's effects, GPL-3.0-or-later), so the
firmware is GPL-3.0-or-later. See [LICENSING.md](../../LICENSING.md).

## Layout

```
apps/seqtrak/
  main.cpp           menu
  monitor_page.cpp   the monitor
  help_page.cpp      key reference
  fx_page.cpp        MIDI FX: clock, routes, effect settings
  midi_hub.cpp       reads USB and TRS on every page, feeds the router
lib/seqtrak/         SEQTRAK SysEx library (portable C++, no hardware)
  test/run.sh        unit tests on a PC
lib/midifx/          midipal effects + router (portable C++, GPL-3)
  test/run.sh        unit tests on a PC
```
