// Copyright 2026 the picoTracker SEQTRAK firmware authors.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// PC tests for lib/modgen. Run test/run.sh; pass -v to print curves.
#include <stdio.h>
#include <string.h>
#include <initializer_list>
#include "modgen/bouncing_ball.h"
#include "modgen/bytebeat.h"
#include "modgen/euclid.h"
#include "modgen/shift_register.h"
#include "modgen/tonnetz.h"
#include "modgen/turing.h"
#include "modgen/envelope.h"
#include "modgen/fade.h"
#include "modgen/lorenz.h"
#include "modgen/poly_lfo.h"

using namespace modgen;

static int failures = 0;
static bool verbose = false;
#define CHECK(cond)                                                     \
  do {                                                                  \
    if (!(cond)) {                                                      \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);            \
      failures++;                                                       \
    }                                                                   \
  } while (0)

static void testLfoPeriod() {
  // Sine-ish shape, 96 steps per cycle: the output's maximum comes back
  // after 96 steps.
  PolyLfo lfo;
  lfo.set_shape(0);
  lfo.set_shape_spread(32767);
  lfo.set_spread(32768);
  lfo.set_coupling(32768);
  lfo.set_attenuation(65535);
  uint32_t inc = 0xffffffffu / 96 + 1;
  int firstMax = -1, secondMax = -1;
  uint16_t prev2 = 0, prev1 = 0;
  lfo.Render(inc, true);
  uint16_t lo = 65535, hi = 0;
  for (int i = 1; i < 300; i++) {
    lfo.Render(inc, false);
    uint16_t v = lfo.dac_code(0);
    if (v < lo) lo = v;
    if (v > hi) hi = v;
    if (i >= 2 && prev1 >= prev2 && prev1 > v) {
      if (firstMax < 0) firstMax = i - 1;
      else if (secondMax < 0) secondMax = i - 1;
    }
    prev2 = prev1;
    prev1 = v;
  }
  CHECK(firstMax >= 0 && secondMax - firstMax == 96);
  CHECK(lo < 2000 && hi > 63000);
  if (verbose) printf("lfo: max at %d and %d, range %u..%u\n", firstMax,
                      secondMax, lo, hi);
}

static void testLfoQuadrature() {
  // Spread 3/4 of the way: channel B lags A by a quarter cycle-ish; at
  // least the four outputs must differ.
  PolyLfo lfo;
  lfo.set_shape(0);
  lfo.set_spread(32768 + 16384);
  lfo.set_attenuation(65535);
  uint32_t inc = 0xffffffffu / 96 + 1;
  lfo.Render(inc, true);
  for (int i = 0; i < 30; i++) lfo.Render(inc, false);
  CHECK(lfo.dac_code(0) != lfo.dac_code(1));
  CHECK(lfo.dac_code(1) != lfo.dac_code(2));
}

static void testEnvelopeAdsr() {
  MultistageEnvelope env;
  env.set_attack_shape(ENV_SHAPE_LINEAR);
  env.set_decay_shape(ENV_SHAPE_LINEAR);
  env.set_release_shape(ENV_SHAPE_LINEAR);
  env.set_adsr(10, 10, 16384, 20);
  CHECK(env.Process(0) == 0); // idle
  uint16_t v = env.Process(CONTROL_GATE | CONTROL_GATE_RISING);
  CHECK(v < 100);
  uint16_t peak = 0;
  for (int i = 0; i < 12; i++) {
    v = env.Process(CONTROL_GATE);
    if (v > peak) peak = v;
  }
  CHECK(peak > 32000);
  for (int i = 0; i < 30; i++) v = env.Process(CONTROL_GATE);
  CHECK(v > 16000 && v < 16800); // sustain
  env.Process(CONTROL_GATE_FALLING);
  int steps = 0;
  while (v > 0 && steps < 100) {
    v = env.Process(0);
    steps++;
  }
  CHECK(v == 0 && steps >= 18 && steps <= 23);
  CHECK(env.done());
  if (verbose) printf("env: peak %u, release in %d steps\n", peak, steps);
}

static void testEnvelopeLoop() {
  // AD loop: keeps cycling while the gate is high.
  MultistageEnvelope env;
  env.set_attack_shape(ENV_SHAPE_LINEAR);
  env.set_decay_shape(ENV_SHAPE_LINEAR);
  env.set_ad(4, 4, 0, 2);
  env.Process(CONTROL_GATE | CONTROL_GATE_RISING);
  int peaks = 0;
  uint16_t prev = 0;
  bool rising = true;
  for (int i = 0; i < 40; i++) {
    uint16_t v = env.Process(CONTROL_GATE);
    if (rising && v < prev) {
      peaks++;
      rising = false;
    } else if (!rising && v > prev) {
      rising = true;
    }
    prev = v;
  }
  CHECK(peaks >= 4);
  CHECK(!env.done());
}

static void testBall() {
  BouncingBall ball;
  ball.set_gravity(8192);
  ball.set_bounce_loss(20000);
  ball.set_initial_amplitude(65535);
  ball.set_initial_velocity(0);
  int32_t v = ball.Process(CONTROL_GATE_RISING);
  CHECK(v > 30000);
  int bounces = 0, steps = 0;
  int32_t prev = v, peak = 0, lastPeak = 1 << 30;
  bool falling = true, decaying = true;
  for (; steps < 20000 && bounces < 6; steps++) {
    v = ball.Process(0);
    if (falling && v > prev) {  // left the floor
      bounces++;
      falling = false;
      peak = v;
    } else if (!falling && v < prev) {
      if (peak > lastPeak) decaying = false;
      lastPeak = peak;
      falling = true;
    }
    if (!falling && v > peak) peak = v;
    prev = v;
  }
  CHECK(bounces == 6);
  CHECK(decaying);
  if (verbose) printf("ball: %d bounces in %d steps\n", bounces, steps);
}

static void testLorenz() {
  LorenzGenerator lz;
  uint16_t lo[LORENZ_OUTPUT_LAST], hi[LORENZ_OUTPUT_LAST];
  for (int i = 0; i < LORENZ_OUTPUT_LAST; i++) {
    lo[i] = 65535;
    hi[i] = 0;
  }
  for (int i = 0; i < 20000; i++) {
    lz.Process(230, 5);
    for (int o = 0; o < LORENZ_OUTPUT_LAST; o++) {
      uint16_t v = lz.value(o);
      if (v < lo[o]) lo[o] = v;
      if (v > hi[o]) hi[o] = v;
    }
  }
  for (int o = 0; o < LORENZ_OUTPUT_LAST; o++) {
    if (verbose) printf("lorenz %s: %u..%u\n", kLorenzOutputLabels[o], lo[o], hi[o]);
    CHECK(hi[o] - lo[o] > 8000); // it moves
  }
}

static void testFade() {
  Fade f;
  f.set(1000);
  CHECK(f.Process() == 1000 && !f.active());
  f.start(0, 60000, 10, ENV_SHAPE_LINEAR);
  uint16_t v = 0;
  int steps = 0;
  while (f.active() && steps < 100) {
    uint16_t n = f.Process();
    CHECK(n >= v);
    v = n;
    steps++;
  }
  CHECK(v == 60000 && steps == 10);
  // retarget from the middle of a ramp: no jump
  f.start(0, 60000, 10, ENV_SHAPE_LINEAR);
  for (int i = 0; i < 5; i++) v = f.Process();
  f.retarget(0, 4, ENV_SHAPE_LINEAR);
  uint16_t n = f.Process();
  CHECK(n < v && v - n < 10000);
  for (int i = 0; i < 3; i++) n = f.Process();
  CHECK(n == 0 && !f.active());
  f.retarget(500, 0, ENV_SHAPE_LINEAR);
  CHECK(f.value() == 500);
}

static void testTuring() {
  // Probability 0 locks the loop: the register repeats every `length` clocks
  TuringShiftRegister t;
  t.set_length(8);
  t.set_probability(0);
  uint32_t first[8];
  for (int i = 0; i < 8; i++) first[i] = t.Clock();
  bool same = true;
  for (int i = 0; i < 8; i++) same &= t.Clock() == first[i];
  CHECK(same);
  // Always flip: a new value on every clock
  t.set_probability(255);
  uint32_t a = t.value();
  for (int i = 0; i < 16; i++) {
    uint32_t v = t.Clock();
    CHECK(v != a);
    a = v;
  }
  // Half: it changes and stays within the length
  t.set_probability(128);
  int changes = 0;
  uint32_t prev = t.value();
  for (int i = 0; i < 64; i++) {
    uint32_t v = t.Clock();
    CHECK(v < 256);
    changes += v != prev;
    prev = v;
  }
  CHECK(changes > 20);
}

static void testEuclid() {
  CHECK(EuclideanPattern(8, 3, 0) == 0x49);  // x..x..x. (bits 0, 3, 6)
  CHECK(EuclideanPattern(16, 4, 0) == 0x1111);
  CHECK(EuclideanPattern(4, 0, 0) == 0);
  CHECK(EuclideanPattern(4, 9, 0) == 0xF);
  CHECK(EuclideanPattern(8, 3, 1) == 0x92); // rotated one step later
  CHECK(EuclideanPattern(32, 32, 5) == 0xffffffffu);
  for (int s = 1; s <= 32; s++) {
    for (int b = 0; b <= s; b++) {
      CHECK(__builtin_popcount(EuclideanPattern(s, b, 3)) == b);
    }
  }
}

static void testTonnetz() {
  TonnetzState s;
  s.render(60, 0);
  CHECK(s.output(1) == 60 && s.output(2) == 64 && s.output(3) == 67); // C
  s.apply(TRANSFORM_P);
  s.render(60, 0);
  CHECK(s.output(2) == 63 && s.chord().mode() == MODE_MINOR); // Cm
  s.apply(TRANSFORM_P);
  s.apply(TRANSFORM_R); // C -> Am: A C E
  s.render(60, 0);
  int notes[3] = {s.output(1) % 12, s.output(2) % 12, s.output(3) % 12};
  bool a = false, c = false, e = false;
  for (int n : notes) {
    a |= n == 9;
    c |= n == 0;
    e |= n == 4;
  }
  CHECK(a && c && e && s.chord().mode() == MODE_MINOR);
  s.reset(MODE_MAJOR);
  s.apply(TRANSFORM_L); // C -> Em: E G B
  s.render(60, 0);
  int sum = (s.output(1) + s.output(2) + s.output(3)) % 12;
  CHECK(sum == (4 + 7 + 11) % 12);
  // Inversion 1 moves the lowest note up an octave
  s.reset(MODE_MAJOR);
  s.render(60, 1);
  CHECK(s.output(1) == 64 && s.output(2) == 67 && s.output(3) == 72);
}

static void testShiftRegister() {
  ShiftRegister sr;
  for (int i = 0; i < 20; i++) sr.Clock((int16_t)i, 2, false, 8);
  // last written 19; tap 0 = 2 back, tap 1 = 2 + 3 back, ...
  CHECK(sr.tap(0) == 17 && sr.tap(1) == 14 && sr.tap(2) == 11 && sr.tap(3) == 8);
  sr.Clock(20, 0, false, 8, true);
  CHECK(sr.tap(0) == 20 && sr.tap(1) == 19 && sr.tap(3) == 17);
  // Frozen: tap 0 cycles through the last `hold` values
  int seen[4];
  for (int i = 0; i < 4; i++) {
    sr.Clock(99, 0, true, 4);
    seen[i] = sr.tap(0);
  }
  CHECK(seen[0] == 17 && seen[1] == 18 && seen[2] == 19 && seen[3] == 20);
  sr.Clock(99, 0, true, 4);
  CHECK(sr.tap(0) == 17);
}

static void testByteBeat() {
  // Every equation, every parameter corner: no trap, output varies
  ByteBeat b;
  for (int e = 0; e < ByteBeat::kNumEquations; e++) {
    b.set_equation((uint8_t)e);
    for (int p : {0, 1, 127, 255}) {
      b.set_p0((uint8_t)p);
      b.set_p1((uint8_t)(255 - p));
      b.set_p2((uint8_t)p);
      b.set_stride(97);
      b.Reset();
      for (int i = 0; i < 300; i++) b.Step();
    }
  }
  // Loop: the same samples come back after `loop` steps
  b.set_equation(1);
  b.set_p0(100);
  b.set_stride(331);
  b.set_loop(16);
  b.Reset();
  uint8_t first[16];
  for (int i = 0; i < 16; i++) first[i] = b.Step();
  bool same = true, varied = false;
  for (int i = 0; i < 16; i++) {
    uint8_t v = b.Step();
    same &= v == first[i];
    varied |= first[i] != first[0];
  }
  CHECK(same && varied);
}

int main(int argc, char **argv) {
  verbose = argc > 1 && !strcmp(argv[1], "-v");
  testLfoPeriod();
  testLfoQuadrature();
  testEnvelopeAdsr();
  testEnvelopeLoop();
  testBall();
  testLorenz();
  testFade();
  testTuring();
  testEuclid();
  testTonnetz();
  testShiftRegister();
  testByteBeat();
  if (failures) {
    printf("%d check(s) failed\n", failures);
    return 1;
  }
  printf("modgen: all tests passed\n");
  return 0;
}
