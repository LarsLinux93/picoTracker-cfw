# lib/modgen: modulation sources

Control signals for automation and note generator cores, ported from
[Ornament & Crime](https://github.com/mxmxmx/O_C) (O_C), which carries
Mutable Instruments code by Olivier (now Emilie) Gillet. Plain C++ with no
hardware code. `lib/midifx` wraps each source as a CC modulator effect
(`midifx/modulators.h`); the song mode's automation lane will use them too.

| Class | From O_C | What it is | Steps |
|---|---|---|---|
| `PolyLfo` | `frames_poly_lfo` (app "Quadraturia") | Four LFOs from one phasor: 17 wavetables morphed by Shape, shape and phase spread, coupling, rate ratios, XOR and AM between outputs | one per clock tick; the caller passes 2^32 / ticks per cycle |
| `MultistageEnvelope` | `peaks_multistage_envelope` ("Piqued") | ADSR, AD, AR and looping AD with 11 segment shapes and reset modes | one per tick; segment times are in ticks |
| `LorenzGenerator` | `streams_lorenz_generator` ("Lorenz") | One Lorenz and one Rössler attractor, six outputs | any; the midifx wrapper runs 16 per tick |
| `BouncingBall` | `peaks_bouncing_balls` ("Dialectic Ping Pong") | A ball thrown on each trigger, falling and bouncing with loss | any; the wrapper runs 32 per tick |
| `TuringShiftRegister` | `util/util_turing.h` | Looping shift register that flips its lowest bit with a probability | one per step |
| `EuclideanPattern` | our own (O_C uses tables) | Euclidean rhythm as a bit mask, with rotation | - |
| `ShiftRegister` | `util/util_ringbuffer.h`, `APP_ASR.ino` ("CopierMaschine") | 256-entry analog shift register with four indexed taps and freeze | one per step |
| `TonnetzState` | `tonnetz/*.h` ("Harrington 1200") | Triads and the P, L, R, N, S, H transforms, with inversions | one per transform |
| `ByteBeat` | `peaks_bytebeat` | 16 bytebeat equations; every division by zero and over-long shift is made safe | one per step |
| `Fade` | our own | A ramp from one value to another over n steps along an envelope shape; retarget() starts a new ramp from the current value | one per tick |

`resources.cpp` holds O_C's lookup tables (wavetables, envelope shapes,
gravity and Lorenz rate), copied unchanged.

What changed in the port: times are counted in clock ticks, not in audio
samples, so everything follows the tempo; the O_C apps' menus, CV inputs,
previews and second Lorenz system are gone; one AM read before the first
LFO channel and a 32-bit overflow in the Lorenz output scaling are fixed.
Each ported file says what changed in its header.

**Licence.** The ported files and `resources.cpp` are MIT and keep their
MIT notice. Our own files (`fade.h`, `euclid.h`, the tests) are GPL-3.0-or-later like
the rest of our code. See [LICENSING.md](../../LICENSING.md).

## Tests

```sh
lib/modgen/test/run.sh       # -v prints a few measured values
```

They check the LFO period and range, ADSR and looping envelopes, that the
ball's bounces shrink, that both attractors move across their range, and
fade timing and retargeting, Turing loops, Euclidean patterns, triad
transforms, the shift register taps and freeze, and every bytebeat
equation at extreme settings.
