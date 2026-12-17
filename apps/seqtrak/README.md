# SEQTRAK app

The picoTracker as a companion for the Yamaha SEQTRAK. The SEQTRAK is the
USB host; the picoTracker is a USB MIDI device plugged into it.

This is step 1 of the plan: a **monitor** that shows what the SEQTRAK sends
and has a few test actions. It answers the hardware questions H1-H6 before
the real features are built. All SEQTRAK knowledge comes from the official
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

A track row lights up green for a moment on every note that arrives.

| Keys | What it does |
|---|---|
| UP / DOWN | select a track |
| LEFT / RIGHT | Pattern Select -/+ for the track (SysEx parameter change `30 5p 0F`) |
| ENTER (hold) | play C-4 on the track's channel |
| ALT+ENTER | mute on/off for the track (CC23) |
| EDIT | read the track's sound name (whole-sound dump request) |
| ALT+EDIT | read all 11 sound names |
| PLAY | send START and MIDI clock at 120 BPM; again sends STOP |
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

Sending clock here jitters by a few milliseconds, because it runs in the
main loop. That is fine for the test; the real MIDI engine will run on the
second core.

## Layout

```
apps/seqtrak/
  main.cpp           menu
  monitor_page.cpp   the monitor
  help_page.cpp      key reference
lib/seqtrak/         SEQTRAK SysEx library (portable C++, no hardware)
  test/run.sh        unit tests on a PC
```
