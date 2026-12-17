// Copyright 2026 the picoTracker SEQTRAK firmware authors.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Unit tests for lib/midifx, run on a PC: lib/midifx/test/run.sh
#include "midifx/effects.h"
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
  if (failures) {
    printf("%d check(s) failed\n", failures);
    return 1;
  }
  printf("all midifx tests passed\n");
  return 0;
}
