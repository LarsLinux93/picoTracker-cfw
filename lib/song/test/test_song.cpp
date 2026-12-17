// Copyright 2026 the picoTracker SEQTRAK firmware authors.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// PC tests for lib/song. Run test/run.sh.
#include "seqtrak/sysex.h"
#include "song/song.h"
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

using namespace song;

static int failures = 0;
#define CHECK(cond)                                                     \
  do {                                                                  \
    if (!(cond)) {                                                      \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);            \
      failures++;                                                       \
    }                                                                   \
  } while (0)

struct Event {
  int tick;
  bool sysex;
  int track, offset, value; // sysex: part (or -1 = project), offset, data
  midifx::Msg m;
};

struct Capture : Output {
  std::vector<Event> events;
  int tick = 0;
  void sysex(const uint8_t *b, size_t n) override {
    seqtrak::Message msg = seqtrak::parse(b, n);
    CHECK(msg.kind == seqtrak::Kind::Parameter && msg.dataLength == 1);
    Event e = {tick, true, -1, msg.address.low, msg.data[0], {0, 0, 0}};
    if (msg.address.mid >= 0x50) e.track = msg.address.mid & 0x0F;
    events.push_back(e);
  }
  void message(const midifx::Msg &m) override {
    events.push_back({tick, false, 0, 0, 0, m});
  }
  std::vector<Event> patterns() const {
    std::vector<Event> r;
    for (const Event &e : events) {
      if (e.sysex && e.offset == seqtrak::TRACK_PATTERN_SELECT) r.push_back(e);
    }
    return r;
  }
  std::vector<Event> ccs(int cc) const {
    std::vector<Event> r;
    for (const Event &e : events) {
      if (!e.sysex && e.m.data1 == cc) r.push_back(e);
    }
    return r;
  }
};

static void run(Engine &e, Capture &c, int ticks) {
  for (int i = 0; i < ticks; i++) {
    e.clock();
    c.tick++;
  }
}

// Two rows: scene 1 (pattern 1 everywhere) 1 bar x2, scene 2 for 2 bars
static void twoRows(Song &s) {
  s.init();
  s.length = 2;
  s.rows[0].scene = 0;
  s.rows[0].bars = 1;
  s.rows[0].repeats = 2;
  s.rows[1].scene = 1;
  s.rows[1].bars = 2;
}

static void testSceneTiming() {
  Song s;
  twoRows(s);
  Capture c;
  Engine e(s, c);
  e.start();
  // Start sends scene 1: 11 Pattern Selects to pattern 1 (value 0)
  CHECK(c.patterns().size() == 11);
  CHECK(c.patterns()[0].value == 0 && c.patterns()[10].track == 10);
  c.events.clear();
  run(e, c, 96 * 2); // ticks 0..191: the whole of row 1
  // Scene 2 went out on tick 191, 1 tick before the bar line
  std::vector<Event> p = c.patterns();
  CHECK(p.size() == 11);
  CHECK(!p.empty() && p[0].tick == 96 * 2 - 1 && p[0].value == 1);
  run(e, c, 1);
  CHECK(e.row() == 1 && e.bar() == 0);
  CHECK(c.patterns().size() == 11); // not sent again at the bar line
  // Loop: back to row 1 after 2 bars of row 2
  run(e, c, 96 * 2);
  CHECK(e.row() == 0);
  CHECK(c.patterns().size() == 22);
  // Same scene again: nothing to send when nothing changed
  c.events.clear();
  run(e, c, 96 * 2);
  CHECK(e.row() == 1 && c.patterns().size() == 11);
}

static void testNoLoopAndCue() {
  Song s;
  twoRows(s);
  s.loop = false;
  Capture c;
  Engine e(s, c);
  e.cue(1);
  e.start();
  CHECK(e.row() == 1);
  run(e, c, 96 * 2 + 10);
  CHECK(e.finished());
  // Cue while playing: jump at the next bar line
  Engine e2(s, c);
  e2.start();
  run(e2, c, 10);
  e2.cue(1);
  run(e2, c, 86); // ticks 10..95
  CHECK(e2.row() == 0);
  run(e2, c, 1); // tick 96: the bar line
  CHECK(e2.row() == 1 && e2.repeat() == 0 && e2.cued() < 0);
}

static void testLanes() {
  Song s;
  twoRows(s);
  s.lanes[0].kind = LANE_CC;
  s.lanes[0].channel = 0;
  s.lanes[0].cc = 102;
  s.lanes[1].kind = LANE_VOLUME;
  s.lanes[1].channel = 7; // SYNTH 1
  // Row 1 (2 bars in all): lane 1 fades 0 -> 127; lane 2 jumps to 100
  s.rows[0].lanes[0] = {0, 127, 0};
  s.rows[0].lanes[1] = {100, KEEP, 0};
  // Row 2: lane 1 carries on from 127 down to 27; lane 2 untouched
  s.rows[1].lanes[0] = {KEEP, 27, 0};
  Capture c;
  Engine e(s, c);
  e.start();
  run(e, c, 1);
  std::vector<Event> l1 = c.ccs(102), l2 = c.ccs(7);
  CHECK(l1.size() == 1 && l1[0].m.data2 == 0);
  CHECK(l2.size() == 1 && l2[0].m.data2 == 100 && l2[0].m.channel() == 7);
  run(e, c, 95);
  l1 = c.ccs(102);
  CHECK(!l1.empty() && l1.back().m.data2 >= 62 && l1.back().m.data2 <= 65);
  run(e, c, 96);
  l1 = c.ccs(102);
  // 127 in 7 bits a little before the row's last tick (191)
  CHECK(!l1.empty() && l1.back().m.data2 == 127 && l1.back().tick >= 186);
  // Changes only: each value once, rising
  bool rising = true;
  for (size_t i = 1; i < l1.size(); i++) rising &= l1[i].m.data2 > l1[i - 1].m.data2;
  CHECK(rising);
  run(e, c, 192);
  l1 = c.ccs(102);
  CHECK(l1.back().m.data2 == 27);
  CHECK(c.ccs(7).size() == 1); // lane 2 only once
}

static void testMuteSolo() {
  Song s;
  s.init();
  s.scenes[0].mute[2] = 1;  // CLAP muted
  s.scenes[0].mute[3] = 0;
  s.scenes[0].solo = 8;
  Capture c;
  Engine e(s, c);
  e.start();
  std::vector<Event> m = c.ccs(23);
  CHECK(m.size() == 2 && m[0].m.channel() == 2 && m[0].m.data2 == 127 &&
        m[1].m.data2 == 0);
  bool solo = false;
  for (const Event &ev : c.events) {
    solo |= ev.sysex && ev.track < 0 && ev.offset == seqtrak::PROJECT_SOLO_TRACK &&
            ev.value == 8;
  }
  CHECK(solo);
}

static void collect(void *ctx, const char *line) {
  static_cast<std::string *>(ctx)->append(line).append("\n");
}

static void testFile() {
  Song a;
  twoRows(a);
  a.beatsPerBar = 3;
  a.lead = 2;
  a.loop = false;
  a.lanes[2].kind = LANE_VOLUME;
  a.lanes[2].channel = 9;
  a.scenes[4].mute[5] = 1;
  a.scenes[4].solo = 0;
  a.rows[1].lanes[2] = {KEEP, 64, 3};
  std::string text;
  a.write(collect, &text);
  Song b;
  b.init();
  b.length = 1;
  size_t pos = 0;
  int bad = 0;
  while (pos < text.size()) {
    size_t nl = text.find('\n', pos);
    std::string line = text.substr(pos, nl - pos);
    bad += !b.parseLine(line.c_str());
    pos = nl + 1;
  }
  CHECK(bad == 0);
  std::string again;
  b.write(collect, &again);
  CHECK(again == text);
  CHECK(b.beatsPerBar == 3 && b.lead == 2 && !b.loop && b.length == 2);
  CHECK(b.rows[1].lanes[2].to == 64 && b.rows[1].lanes[2].from == KEEP);
  CHECK(b.scenes[4].mute[5] == 1 && b.scenes[4].solo == 0);
  CHECK(!b.parseLine("row 1 bars 99"));
  CHECK(b.parseLine("# a comment"));
}

static void testEditRows() {
  Song s;
  twoRows(s);
  CHECK(s.insertRow(0) && s.length == 3 && s.rows[1].repeats == 2 &&
        s.rows[2].scene == 1);
  CHECK(s.deleteRow(0) && s.length == 2);
  CHECK(s.deleteRow(1) && !s.deleteRow(0) && s.length == 1);
}

int main() {
  testSceneTiming();
  testNoLoopAndCue();
  testLanes();
  testMuteSolo();
  testFile();
  testEditRows();
  if (failures) {
    printf("%d check(s) failed\n", failures);
    return 1;
  }
  printf("song: all tests passed\n");
  return 0;
}
