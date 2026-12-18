// Copyright 2026 the picoTracker SEQTRAK firmware authors.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// PC tests for lib/song. Run test/run.sh.
#include "seqtrak/sysex.h"
#include "song/song.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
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

static Row makeRow(int pattern, uint16_t muted, int steps, int repeats) {
  Row r;
  for (uint8_t t = 0; t < kTracks; t++) r.pattern[t] = (uint8_t)pattern;
  r.muted = muted;
  r.steps = (uint8_t)steps;
  r.repeats = (uint8_t)repeats;
  return r;
}

static const uint16_t ALL = (1u << kTracks) - 1;

static void testSnapshot() {
  Snapshot s;
  for (uint8_t t = 0; t < kTracks; t++) s.pattern[t] = 1; // pattern 2
  s.patternSteps[0][1] = 32;
  s.patternSteps[3][1] = 128;
  s.patternSteps[4][0] = 64; // not selected
  s.muted = 1u << 3;         // the 128-step track is muted
  CHECK(s.sceneSteps() == 32);
  s.muted = 0;
  CHECK(s.sceneSteps() == 128);
  s.muted = ALL; // everything muted: the longest of all
  CHECK(s.sceneSteps() == 128);
  s.volume[2] = 77;
  Row r = s.toRow();
  CHECK(r.steps == 128 && r.repeats == 1 && r.volume[2] == 77 &&
        r.pattern[5] == 1 && r.muted == ALL);
}

static void testEditing() {
  Song s;
  s.init();
  CHECK(s.length == 0);
  CHECK(s.insert(0, makeRow(0, 0, 16, 1)));
  CHECK(s.insert(1, makeRow(2, 0, 16, 1)));
  CHECK(s.insert(1, makeRow(1, 0, 16, 1))); // in between
  CHECK(s.length == 3);
  CHECK(s.rows[0].pattern[0] == 0 && s.rows[1].pattern[0] == 1 &&
        s.rows[2].pattern[0] == 2);
  CHECK(!s.insert(5, makeRow(0, 0, 16, 1)));
  CHECK(s.move(2, -1) && s.rows[1].pattern[0] == 2);
  CHECK(!s.move(0, -1));
  CHECK(s.remove(0) && s.length == 2 && s.rows[0].pattern[0] == 2);
  for (int i = s.length; i < kRows; i++) s.insert((uint8_t)i, Row());
  CHECK(s.length == kRows && !s.insert(0, Row()));
}

static void testFadeCandidates() {
  Song s;
  s.init();
  // track 0 plays always; track 1 comes in at row 1; track 2 leaves after 1
  s.insert(0, makeRow(0, (1u << 1) | (ALL & ~7u), 16, 1));
  s.insert(1, makeRow(0, ALL & ~7u, 16, 1));
  s.insert(2, makeRow(0, (1u << 2) | (ALL & ~7u), 16, 1));
  CHECK(s.fadeInTracks(1) == (1u << 1));
  CHECK(s.fadeOutTracks(1) == (1u << 2));
  CHECK(s.fadeInTracks(0) == (1u << 2)); // loop: after row 2 comes row 0
  s.loop = false;
  CHECK(s.fadeInTracks(0) == 0);
  CHECK(s.fadeOutTracks(2) == 0);
}

static void testPlayback() {
  Song s;
  s.init();
  s.lead = 1;
  s.insert(0, makeRow(0, 0, 16, 2)); // 1 bar x2 = 192 ticks
  s.insert(1, makeRow(1, 1u << 0, 24, 1)); // 24 steps = 144 ticks, kick muted
  Capture c;
  Engine e(s, c);
  e.start();
  // Start: every pattern and mute goes out once
  CHECK(c.patterns().size() == kTracks);
  CHECK(c.ccs(23).size() == kTracks);
  c.events.clear();
  run(e, c, 192);
  // Row 1's scene went out at tick 191, one tick before it starts
  std::vector<Event> p = c.patterns();
  CHECK(p.size() == kTracks && p[0].tick == 191 && p[0].value == 1);
  std::vector<Event> m = c.ccs(23);
  CHECK(m.size() == 1 && m[0].tick == 191 && m[0].m.status == 0xB0 &&
        m[0].m.data2 == 127);
  CHECK(e.row() == 0);
  run(e, c, 1); // the 193rd clock starts row 1
  CHECK(e.row() == 1);
  c.events.clear();
  run(e, c, 143); // row 1 lasts 24 steps = 144 ticks, then back to row 0
  CHECK(e.row() == 1);
  CHECK(c.patterns().size() == kTracks && c.patterns()[0].tick == 192 + 143);
  run(e, c, 1);
  CHECK(e.row() == 0);
  // No volumes are sent without fades
  CHECK(c.ccs(7).empty());

  // Without loop the song ends on the last row and holds it
  s.loop = false;
  e.start();
  run(e, c, 192 + 144 + 5);
  CHECK(e.finished() && e.row() == 1);
}

static void testCue() {
  Song s;
  s.init();
  s.insert(0, makeRow(0, 0, 16, 4));
  s.insert(1, makeRow(1, 0, 16, 1));
  s.insert(2, makeRow(2, 0, 16, 1));
  Capture c;
  Engine e(s, c);
  e.start();
  run(e, c, 10);
  e.cue(2); // jumps at the end of the current pass (tick 96)
  c.events.clear();
  run(e, c, 86);
  CHECK(e.row() == 0);
  run(e, c, 1);
  CHECK(e.row() == 2);
  CHECK(c.patterns().size() == kTracks && c.patterns()[0].value == 2 &&
        c.patterns()[0].tick == 10 + 85);
}

static void testFades() {
  Song s;
  s.init();
  s.lead = 1;
  // Row 0: SYNTH 1 (track 7) muted. Row 1: it plays, fades in over 1 bar.
  // Row 1: track 2 plays, muted in row 2, fades out over 1 bar.
  Row a = makeRow(0, 1u << 7, 16, 1);
  Row b = makeRow(0, 0, 16, 2);
  b.volume[7] = 120;
  b.volume[2] = 90;
  b.fadeIn[7] = 1;
  b.fadeOut[2] = 1;
  Row d = makeRow(0, 1u << 2, 16, 1);
  d.volume[7] = 120; // as in row 1, so only track 2 changes
  s.insert(0, a);
  s.insert(1, b);
  s.insert(2, d);
  s.loop = false;
  Capture c;
  Engine e(s, c);
  e.start();
  c.events.clear();
  run(e, c, 96); // row 0
  // At tick 95: SYNTH 1 volume 0, then its unmute
  std::vector<Event> v = c.ccs(7), m = c.ccs(23);
  CHECK(v.size() == 1 && v[0].tick == 95 && v[0].m.status == 0xB7 &&
        v[0].m.data2 == 0);
  CHECK(m.size() == 1 && m[0].m.status == 0xB7 && m[0].m.data2 == 0);
  c.events.clear();
  run(e, c, 192); // row 1, 2 bars
  v = c.ccs(7);
  // SYNTH 1 rises to 120 during the first bar (full on its last tick)
  int last7 = -1, last2 = -1, max2 = -1;
  bool rising = true;
  for (const Event &ev : v) {
    if (ev.m.status == 0xB7) {
      if (ev.m.data2 < last7) rising = false;
      last7 = ev.m.data2;
      CHECK(ev.tick < 96 + 96);
    }
    if (ev.m.status == 0xB2) {
      last2 = ev.m.data2;
      if (ev.m.data2 > max2) max2 = ev.m.data2;
      CHECK(ev.tick >= 96 + 96); // only in the last bar
    }
  }
  CHECK(rising && last7 == 120);
  CHECK(max2 <= 90 && last2 == 0);
  CHECK(e.volumeSent(2) == 0);
  // Row 2 mutes track 2 (sent one tick early), then gives back its volume
  c.events.clear();
  run(e, c, 2);
  v = c.ccs(7);
  // (the volume captured with row 2: 100)
  CHECK(v.size() == 1 && v[0].m.status == 0xB2 && v[0].m.data2 == 100);
  CHECK(e.volumeSent(2) == 100);

  // A fade of 0 bars (cut): no volumes at all
  s.rows[1].fadeIn[7] = 0;
  s.rows[1].fadeOut[2] = 0;
  c.events.clear();
  e.start();
  run(e, c, 96 * 4);
  CHECK(c.ccs(7).empty());
}

static void testFile() {
  Song s;
  s.init();
  s.lead = 3;
  s.loop = false;
  Row r = makeRow(4, (1u << 0) | (1u << 10), 48, 3);
  r.pattern[1] = 5;
  r.volume[3] = 12;
  r.fadeIn[4] = 2;
  r.fadeOut[5] = 16;
  s.insert(0, r);
  s.insert(1, makeRow(0, 0, 128, 64));
  std::vector<std::string> lines;
  s.write([](void *ctx, const char *line) {
    static_cast<std::vector<std::string> *>(ctx)->push_back(line);
  }, &lines);
  CHECK(lines.size() == 4);
  CHECK(lines[0] == "seqtrak-song 2");
  CHECK(lines[2].compare(0, 34, "row 56555555555 10000000001 steps ") == 0);
  Song t;
  t.init();
  for (const std::string &l : lines) CHECK(t.parseLine(l.c_str()));
  CHECK(t.lead == 3 && !t.loop && t.length == 2);
  const Row &x = t.rows[0], &y = s.rows[0];
  CHECK(memcmp(x.pattern, y.pattern, kTracks) == 0 && x.muted == y.muted &&
        memcmp(x.volume, y.volume, kTracks) == 0 && x.steps == y.steps &&
        x.repeats == y.repeats && memcmp(x.fadeIn, y.fadeIn, kTracks) == 0 &&
        memcmp(x.fadeOut, y.fadeOut, kTracks) == 0);
  CHECK(t.rows[1].steps == 128 && t.rows[1].repeats == 64);
  // The old format and broken lines are refused
  CHECK(!t.parseLine("seqtrak-song 1"));
  CHECK(!t.parseLine("row 1234 0000 steps 16"));
  CHECK(!t.parseLine("row 11111111111 00000000000 steps 200"));
  CHECK(t.parseLine("# comment"));
}

int main() {
  testSnapshot();
  testEditing();
  testFadeCandidates();
  testPlayback();
  testCue();
  testFades();
  testFile();
  if (failures) {
    printf("%d check(s) failed\n", failures);
    return 1;
  }
  printf("song: all tests passed\n");
  return 0;
}
