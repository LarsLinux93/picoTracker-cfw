// Copyright 2026 the picoTracker SEQTRAK firmware authors.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Unit tests for lib/midifx, run on a PC: lib/midifx/test/run.sh
#include "midifx/effects.h"
#include "midifx/generators.h"
#include "midifx/modulators.h"
#include "midifx/notes.h"
#include "midifx/router.h"
#include <stdio.h>
#include <string.h>
#include <vector>

using namespace midifx;

static int failures = 0;
#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);                   \
      failures++;                                                              \
    }                                                                          \
  } while (0)

enum { USB = 0, TRS = 1 };

struct Sent {
  int tick;
  uint8_t port;
  Msg m;
};

struct Capture : Output {
  std::vector<Sent> sent;
  int tick = 0;
  void send(uint8_t port, const Msg &m) override {
    sent.push_back({tick, port, m});
  }
  std::vector<Sent> noteOns() const {
    std::vector<Sent> r;
    for (const Sent &s : sent) {
      if (s.m.isNoteOn()) {
        r.push_back(s);
      }
    }
    return r;
  }
  int count(bool on) const {
    int n = 0;
    for (const Sent &s : sent) {
      n += on ? s.m.isNoteOn() : s.m.isNoteOff();
    }
    return n;
  }
};

static RouteConfig route(uint8_t src, int8_t srcCh, uint8_t dst, int8_t dstCh) {
  RouteConfig c;
  c.enabled = true;
  c.srcPort = src;
  c.srcChannel = srcCh;
  c.dstPort = dst;
  c.dstChannel = dstCh;
  return c;
}

static void runTicks(Router &r, Capture &cap, int n) {
  for (int i = 0; i < n; i++) {
    cap.tick++;
    r.clock();
  }
}

static void testThruAndFilter() {
  Capture cap;
  Router r(cap);
  r.setRoute(0, route(TRS, kAnyChannel, USB, 8)); // keyboard -> SYNTH 2
  r.setRoute(1, route(USB, 9, TRS, kSameChannel)); // DX track -> TRS

  r.input(TRS, Msg::noteOn(0, 60, 100));
  CHECK(cap.sent.size() == 1);
  CHECK(cap.sent[0].port == USB && cap.sent[0].m.status == 0x98);

  r.input(USB, Msg::noteOn(7, 62, 90)); // SYNTH 1: no route
  CHECK(cap.sent.size() == 1);
  r.input(USB, Msg{0xB9, 74, 10}); // DX CC -> TRS, same channel
  CHECK(cap.sent.size() == 2 && cap.sent[1].port == TRS &&
        cap.sent[1].m.status == 0xB9);
}

static void testArpeggiator() {
  Capture cap;
  Router r(cap);
  Arpeggiator arp; // Up, 1 octave, pattern 1 (o-o-...), 1/16, gate 1/32
  r.setRoute(0, route(USB, 7, USB, 8)); // SYNTH 1 -> SYNTH 2
  r.addEffect(0, &arp);
  r.start();
  r.input(USB, Msg::noteOn(7, 60, 100));
  r.input(USB, Msg::noteOn(7, 64, 100));
  r.input(USB, Msg::noteOn(7, 67, 100));
  CHECK(cap.sent.empty()); // held, not played through
  runTicks(r, cap, 48);
  std::vector<Sent> ons = cap.noteOns();
  CHECK(ons.size() == 4);
  if (ons.size() == 4) {
    // 1/16 = 6 ticks; pattern 1 plays every other step
    CHECK(ons[0].tick == 1 && ons[0].m.data1 == 60);
    CHECK(ons[1].tick == 13 && ons[1].m.data1 == 64);
    CHECK(ons[2].tick == 25 && ons[2].m.data1 == 67);
    CHECK(ons[3].tick == 37 && ons[3].m.data1 == 60);
    CHECK(ons[0].m.status == 0x98); // on SYNTH 2's channel
  }
  // each note off 3 ticks (1/32) after its note on
  CHECK(cap.count(false) == 4);
  CHECK(cap.sent[1].m.isNoteOff() && cap.sent[1].tick == 4);

  // Stop releases what is sounding
  cap.sent.clear();
  runTicks(r, cap, 1); // tick 49: C4 again
  r.stop();
  CHECK(cap.count(true) == 1 && cap.count(false) == 1);
  CHECK(r.soundingNotes(0) == 0);

  char text[8];
  arp.format(Arpeggiator::DIVISION, text, sizeof(text));
  CHECK(strcmp(text, "1/16") == 0);
  arp.format(Arpeggiator::DIRECTION, text, sizeof(text));
  CHECK(strcmp(text, "Up") == 0);
}

static void testArpUpDown() {
  Capture cap;
  Router r(cap);
  Arpeggiator arp;
  arp.set(Arpeggiator::DIRECTION, Arpeggiator::UP_DOWN);
  arp.set(Arpeggiator::PATTERN, 15); // 'ooo- ooo- ...'
  arp.set(Arpeggiator::PATTERN, 1);
  arp.set(Arpeggiator::OCTAVES, 2);
  r.setRoute(0, route(TRS, kAnyChannel, TRS, kSameChannel));
  r.addEffect(0, &arp);
  r.start();
  r.input(TRS, Msg::noteOn(0, 60, 100));
  r.input(TRS, Msg::noteOn(0, 67, 100));
  runTicks(r, cap, 12 * 8);
  std::vector<Sent> ons = cap.noteOns();
  static const uint8_t expect[] = {60, 67, 72, 79, 72, 67, 60, 67};
  CHECK(ons.size() == 8);
  for (size_t i = 0; i < ons.size() && i < 8; i++) {
    CHECK(ons[i].m.data1 == expect[i]);
  }
}

static void testDelay() {
  Capture cap;
  Router r(cap);
  Delay delay;
  delay.set(Delay::REPEATS, 2);
  delay.set(Delay::TRANSPOSE, 12);
  r.setRoute(0, route(TRS, 0, USB, 8));
  r.addEffect(0, &delay);
  r.start();
  r.input(TRS, Msg::noteOn(0, 60, 100));
  r.input(TRS, Msg::noteOff(0, 60));
  CHECK(cap.count(true) == 1 && cap.count(false) == 1); // the original
  runTicks(r, cap, 60);
  std::vector<Sent> ons = cap.noteOns();
  CHECK(ons.size() == 3);
  if (ons.size() == 3) {
    CHECK(ons[1].tick == 25 && ons[1].m.data1 == 72 && ons[1].m.data2 == 89);
    CHECK(ons[2].tick == 49 && ons[2].m.data1 == 84 && ons[2].m.data2 == 79);
  }
  CHECK(cap.count(false) == 3);
  char text[8];
  delay.format(Delay::TRANSPOSE, text, sizeof(text));
  CHECK(strcmp(text, "+12") == 0);
}

static void testScale() {
  Capture cap;
  Router r(cap);
  ScaleProcessor scale; // C Ionian, voice 1 an octave down
  r.setRoute(0, route(TRS, kAnyChannel, TRS, kSameChannel));
  r.addEffect(0, &scale);
  r.input(TRS, Msg::noteOn(0, 61, 100)); // C#4 -> C4, plus C3
  CHECK(cap.sent.size() == 2);
  CHECK(cap.sent[0].m.data1 == 60 && cap.sent[1].m.data1 == 48);
  r.input(TRS, Msg::noteOff(0, 61));
  CHECK(cap.count(false) == 2 && r.soundingNotes(0) == 0);

  // Every note lands on the scale
  scale.set(ScaleProcessor::VOICE_1, 0);
  scale.set(ScaleProcessor::ROOT, 2);   // D
  scale.set(ScaleProcessor::SCALE, 6);  // Aeolian (D minor)
  static const bool inDMinor[12] = {1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 1, 0};
  for (uint8_t n = 36; n < 84; n++) {
    cap.sent.clear();
    r.input(TRS, Msg::noteOn(0, n, 100));
    r.input(TRS, Msg::noteOff(0, n));
    CHECK(cap.sent.size() == 2);
    if (!cap.sent.empty()) {
      uint8_t out = cap.sent[0].m.data1;
      CHECK(inDMinor[out % 12]);
      CHECK(out + 2 >= n && out <= n + 2);
    }
  }
}

static void testChord() {
  Capture cap;
  Router r(cap);
  ChordMemory chord; // C minor 7
  r.setRoute(0, route(TRS, kAnyChannel, USB, 7));
  r.addEffect(0, &chord);
  r.input(TRS, Msg::noteOn(0, 62, 100));
  CHECK(cap.sent.size() == 4);
  static const uint8_t dm7[] = {62, 65, 69, 72};
  for (size_t i = 0; i < 4 && i < cap.sent.size(); i++) {
    CHECK(cap.sent[i].m.data1 == dm7[i] && cap.sent[i].m.status == 0x97);
  }
  CHECK(r.soundingNotes(0) == 4);

  // Changing the route releases the four notes
  cap.sent.clear();
  r.setRoute(0, route(TRS, kAnyChannel, USB, 7));
  CHECK(cap.count(false) == 4 && r.soundingNotes(0) == 0);

  // Record a new chord: power chord
  chord.set(ChordMemory::RECORD, 1);
  r.input(TRS, Msg::noteOn(0, 48, 100));
  r.input(TRS, Msg::noteOn(0, 55, 100));
  r.input(TRS, Msg::noteOff(0, 48));
  r.input(TRS, Msg::noteOff(0, 55));
  chord.set(ChordMemory::RECORD, 0);
  CHECK(chord.numNotes() == 2);
  cap.sent.clear();
  r.input(TRS, Msg::noteOn(0, 40, 100));
  CHECK(cap.sent.size() == 2 && cap.sent[1].m.data1 == 47);
}

static void testChain() {
  // Chord into arpeggiator: a single key plays an arpeggiated chord
  Capture cap;
  Router r(cap);
  ChordMemory chord;
  Arpeggiator arp;
  arp.set(Arpeggiator::PATTERN, 15); // 'ooo- ...' -> use pattern 1 below
  arp.set(Arpeggiator::PATTERN, 1);
  r.setRoute(0, route(TRS, kAnyChannel, USB, 8));
  r.addEffect(0, &chord);
  r.addEffect(0, &arp);
  CHECK(r.chainLength(0) == 2 && r.effect(0, 1) == &arp);
  r.start();
  r.input(TRS, Msg::noteOn(0, 60, 100));
  runTicks(r, cap, 48);
  std::vector<Sent> ons = cap.noteOns();
  static const uint8_t cm7[] = {60, 63, 67, 70};
  CHECK(ons.size() == 4);
  for (size_t i = 0; i < ons.size() && i < 4; i++) {
    CHECK(ons[i].m.data1 == cm7[i]);
  }
  // Removing the arpeggiator releases its note
  r.removeEffect(0, 1);
  CHECK(r.chainLength(0) == 1 && r.soundingNotes(0) == 0);
}

static void testConstraint() {
  CHECK(Constraint(61, 0, 1) == 60);   // C# -> C in C major
  CHECK(Constraint(66, 0, 1) == 65);   // F# -> F (tie: lower)
  // midipal: a note below the root wraps up an octave (C#-1 -> C#0)
  CHECK(Constraint(1, 2, 0) == 13);
  CHECK(Transpose(120, 12) == 120);    // out of range: unchanged
  CHECK(Transpose(5, -12) == 5);
}

static std::vector<Sent> ccs(const Capture &cap) {
  std::vector<Sent> r;
  for (const Sent &s : cap.sent) {
    if (s.m.type() == 0xB0) {
      r.push_back(s);
    }
  }
  return r;
}

static void testLfoMod() {
  // One-bar LFO on CC 102, ch 1, range 20..100: sweeps the range once a bar,
  // sends only changes, nothing while stopped.
  Capture cap;
  Router r(cap);
  LfoMod lfo;
  lfo.set(Modulator::MIN, 20);
  lfo.set(Modulator::MAX, 100);
  r.setRoute(0, route(TRS, kAnyChannel, USB, kSameChannel));
  r.addEffect(0, &lfo);
  runTicks(r, cap, 10);
  CHECK(cap.sent.empty());
  r.start();
  runTicks(r, cap, 192);
  std::vector<Sent> c = ccs(cap);
  CHECK(c.size() > 40);
  int lo = 127, hi = 0;
  bool changesOnly = true;
  for (size_t i = 0; i < c.size(); i++) {
    CHECK(c[i].m.status == 0xB0 && c[i].m.data1 == 102);
    lo = c[i].m.data2 < lo ? c[i].m.data2 : lo;
    hi = c[i].m.data2 > hi ? c[i].m.data2 : hi;
    if (i && c[i].m.data2 == c[i - 1].m.data2) changesOnly = false;
  }
  CHECK(lo <= 22 && hi >= 97 && lo >= 20 && hi <= 100);
  CHECK(changesOnly);
  // Four outputs on channels 1-4
  cap.sent.clear();
  lfo.set(Modulator::OUTS, 4);
  lfo.set(LfoMod::PHASE, 32);
  runTicks(r, cap, 24);
  bool seen[4] = {};
  for (const Sent &s : ccs(cap)) {
    if (s.m.channel() < 4) seen[s.m.channel()] = true;
  }
  CHECK(seen[0] && seen[1] && seen[2] && seen[3]);
  // CC+1 spreads over CC numbers instead
  cap.sent.clear();
  lfo.set(Modulator::NEXT, 1);
  runTicks(r, cap, 24);
  bool cc105 = false;
  for (const Sent &s : ccs(cap)) {
    CHECK(s.m.channel() == 0);
    cc105 |= s.m.data1 == 105;
  }
  CHECK(cc105);
}

static void testEnvMod() {
  // Notes pass through and gate the envelope: attack 1/16 (6 ticks) to 127,
  // decay to sustain 64, release to 0 after the note ends.
  Capture cap;
  Router r(cap);
  EnvMod env;
  env.set(EnvMod::ATTACK_SHAPE, modgen::ENV_SHAPE_LINEAR);
  r.setRoute(0, route(TRS, kAnyChannel, USB, kSameChannel));
  r.addEffect(0, &env);
  r.start();
  runTicks(r, cap, 4);
  CHECK(ccs(cap).empty() || ccs(cap).back().m.data2 == 0);
  r.input(TRS, Msg::noteOn(0, 60, 100));
  CHECK(cap.noteOns().size() == 1);
  int peak = 0;
  for (int i = 0; i < 8; i++) {
    runTicks(r, cap, 1);
    peak = env.lastSent(0) > peak ? env.lastSent(0) : peak;
  }
  CHECK(peak == 127);
  runTicks(r, cap, 60);
  CHECK(env.lastSent(0) >= 62 && env.lastSent(0) <= 66);
  r.input(TRS, Msg::noteOff(0, 60));
  runTicks(r, cap, 40);
  CHECK(env.lastSent(0) == 0);
}

static void testChaosAndBalls() {
  Capture cap;
  Router r(cap);
  ChaosMod chaos;
  chaos.set(ChaosMod::SPEED, 100);
  BallsMod balls;
  balls.set(Modulator::CC, 103);
  r.setRoute(0, route(TRS, kAnyChannel, USB, kSameChannel));
  r.addEffect(0, &chaos);
  r.addEffect(0, &balls);
  r.start();
  runTicks(r, cap, 4 * 96);
  int lo[2] = {127, 127}, hi[2] = {0, 0}, n[2] = {};
  for (const Sent &s : ccs(cap)) {
    int k = s.m.data1 == 103;
    n[k]++;
    lo[k] = s.m.data2 < lo[k] ? s.m.data2 : lo[k];
    hi[k] = s.m.data2 > hi[k] ? s.m.data2 : hi[k];
  }
  CHECK(n[0] > 20 && hi[0] - lo[0] > 50);  // chaos wanders widely
  CHECK(n[1] > 20 && hi[1] >= 120 && lo[1] == 0); // the ball lands
  printf("  chaos: %d CCs %d..%d, balls: %d CCs %d..%d\n", n[0], lo[0], hi[0],
         n[1], lo[1], hi[1]);
}

static void testFadeMod() {
  Capture cap;
  Router r(cap);
  FadeMod fade;
  fade.set(Modulator::MIN, 100);
  fade.set(Modulator::MAX, 0); // fade out
  fade.set(FadeMod::LENGTH, 8); // 1 bar
  r.setRoute(0, route(TRS, kAnyChannel, USB, kSameChannel));
  r.addEffect(0, &fade);
  r.start();
  runTicks(r, cap, 1);
  CHECK(fade.lastSent(0) == 100);
  runTicks(r, cap, 47);
  CHECK(fade.lastSent(0) >= 48 && fade.lastSent(0) <= 52);
  runTicks(r, cap, 60);
  CHECK(fade.lastSent(0) == 0);
  // PingPong comes back up
  fade.set(FadeMod::MODE, FadeMod::PING_PONG);
  runTicks(r, cap, 96);
  CHECK(fade.lastSent(0) == 100);
}

static RouteConfig genRoute() { return route(TRS, kAnyChannel, USB, kSameChannel); }

static void testEuclidGen() {
  // 8 steps, 3 beats, 1/16: notes on steps 0, 3, 6 (ticks 0, 18, 36)
  Capture cap;
  Router r(cap);
  EuclidGen e;
  e.set(EuclidGen::STEPS, 8);
  e.set(EuclidGen::BEATS, 3);
  e.set(NoteGenerator::CHANNEL, 10);
  r.setRoute(0, genRoute());
  r.addEffect(0, &e);
  r.start();
  runTicks(r, cap, 48);
  std::vector<Sent> ons = cap.noteOns();
  CHECK(ons.size() == 3);
  if (ons.size() == 3) {
    CHECK(ons[0].tick == 1 && ons[1].tick == 19 && ons[2].tick == 37);
    CHECK(ons[0].m.channel() == 9 && ons[0].m.data1 == 36);
  }
  CHECK(cap.count(false) == 3); // gate 50 %: each released before the next
  // Thru off: input is not passed on
  r.input(TRS, Msg::noteOn(0, 70, 100));
  CHECK(cap.noteOns().size() == 3);
  r.stop();
  CHECK(r.soundingNotes(0) == 0);
}

static void testTuringGen() {
  // Locked loop (Chance 0): the melody repeats every Length steps, on scale
  Capture cap;
  Router r(cap);
  TuringGen t;
  t.set(TuringGen::CHANCE, 0);
  t.set(TuringGen::LENGTH, 8);
  t.set(TuringGen::SCALE, 1); // Ionian
  r.setRoute(0, genRoute());
  r.addEffect(0, &t);
  r.start();
  runTicks(r, cap, 6 * 32);
  std::vector<Sent> ons = cap.noteOns();
  CHECK(ons.size() == 32);
  bool loops = true, onScale = true;
  for (size_t i = 8; i < ons.size(); i++) {
    loops &= ons[i].m.data1 == ons[i - 8].m.data1;
  }
  for (const Sent &o : ons) {
    static const bool major[12] = {1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1};
    onScale &= major[o.m.data1 % 12];
    CHECK(o.m.data1 >= 46 && o.m.data1 <= 73);
  }
  CHECK(loops && onScale);
}

static void testAsrGen() {
  // Input melody comes back on channels 1-4, Index steps apart
  Capture cap;
  Router r(cap);
  AsrGen a;
  a.set(AsrGen::INDEX, 1);
  r.setRoute(0, genRoute());
  r.addEffect(0, &a);
  r.start();
  uint8_t melody[] = {60, 62, 64, 65, 67, 69, 71, 72, 74, 76, 77, 79};
  for (uint8_t n : melody) {
    r.input(TRS, Msg::noteOn(0, n, 100));
    runTicks(r, cap, 6);
  }
  // At the last step (input 79): taps 1, 3, 5 and 7 steps back
  int last[4] = {-1, -1, -1, -1};
  for (const Sent &s : cap.noteOns()) last[s.m.channel()] = s.m.data1;
  CHECK(last[0] == 77 && last[1] == 74 && last[2] == 71 && last[3] == 67);
}

static void testTriadGen() {
  // T1 '-', T2 P: C major, then C minor
  Capture cap;
  Router r(cap);
  TriadGen t;
  t.set(TriadGen::ROOT, 60);
  t.set(TriadGen::T3, 0);
  t.set(TriadGen::T4, 0);
  r.setRoute(0, genRoute());
  r.addEffect(0, &t);
  r.start();
  runTicks(r, cap, 12);
  std::vector<Sent> ons = cap.noteOns();
  CHECK(ons.size() == 6);
  if (ons.size() == 6) {
    CHECK(ons[0].m.data1 == 60 && ons[1].m.data1 == 64 && ons[2].m.data1 == 67);
    CHECK(ons[3].m.data1 == 60 && ons[4].m.data1 == 63 && ons[5].m.data1 == 67);
  }
  // Follow: an incoming note moves the root
  t.set(TriadGen::FOLLOW, 1);
  r.input(TRS, Msg::noteOn(0, 62, 100));
  cap.sent.clear();
  runTicks(r, cap, 6);
  ons = cap.noteOns();
  CHECK(!ons.empty() && ons[0].m.data1 % 12 == 2);
}

static void testByteBeatGen() {
  Capture cap;
  Router r(cap);
  ByteBeatGen b;
  r.setRoute(0, genRoute());
  r.addEffect(0, &b);
  r.start();
  runTicks(r, cap, 6 * 32);
  std::vector<Sent> ons = cap.noteOns();
  CHECK(ons.size() == 32);
  // Loop 16: the second half repeats the first
  bool loops = ons.size() == 32;
  for (size_t i = 16; i < ons.size(); i++) {
    loops &= ons[i].m.data1 == ons[i - 16].m.data1;
  }
  CHECK(loops);
}

int main() {
  Random::Seed(1);
  testConstraint();
  testThruAndFilter();
  testArpeggiator();
  testArpUpDown();
  testDelay();
  testScale();
  testChord();
  testChain();
  testLfoMod();
  testEnvMod();
  testChaosAndBalls();
  testFadeMod();
  testEuclidGen();
  testTuringGen();
  testAsrGen();
  testTriadGen();
  testByteBeatGen();
  if (failures) {
    printf("%d check(s) failed\n", failures);
    return 1;
  }
  printf("all midifx tests passed\n");
  return 0;
}
