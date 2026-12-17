// Copyright 2026 the picoTracker SEQTRAK firmware authors.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <http://www.gnu.org/licenses/>.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#include "song/song.h"
#include "seqtrak/sysex.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace song {

const char *const kLaneKindNames[LANE_KINDS] = {"off", "cc", "vol"};

void Scene::clear() {
  for (uint8_t t = 0; t < kTracks; t++) {
    pattern[t] = KEEP;
    mute[t] = KEEP;
  }
  solo = KEEP;
}

void Song::init() {
  beatsPerBar = 4;
  lead = 1;
  loop = true;
  length = 1;
  for (Lane &l : lanes) l = Lane();
  for (uint8_t s = 0; s < kScenes; s++) {
    scenes[s].clear();
    // Scene n selects pattern n on every track (n = 1..6), a useful start
    if (s < 6) {
      for (uint8_t t = 0; t < kTracks; t++) scenes[s].pattern[t] = (int8_t)s;
    }
  }
  for (Row &r : rows) r = Row();
}

bool Song::insertRow(uint8_t at) {
  if (length >= kRows || at >= length) return false;
  for (uint8_t i = length; i > at + 1; i--) rows[i] = rows[i - 1];
  rows[at + 1] = rows[at];
  length++;
  return true;
}

bool Song::deleteRow(uint8_t at) {
  if (length <= 1 || at >= length) return false;
  for (uint8_t i = at; i + 1 < length; i++) rows[i] = rows[i + 1];
  length--;
  rows[length] = Row();
  return true;
}

// --- Text format ---------------------------------------------------------------

namespace {
void put(char *&p, char *end, const char *fmt, int v) {
  if (p < end) p += snprintf(p, (size_t)(end - p), fmt, v);
  if (p > end) p = end;
}
void putStr(char *&p, char *end, const char *str) {
  if (p < end) p += snprintf(p, (size_t)(end - p), "%s", str);
  if (p > end) p = end;
}
void putKeep(char *&p, char *end, int v) {
  if (v < 0) {
    putStr(p, end, " -");
  } else {
    put(p, end, " %d", v);
  }
}
// Next token; nullptr at the end. Tokens are separated by spaces.
const char *token(const char *&s, char *buf, size_t size) {
  while (*s == ' ' || *s == '\t') s++;
  if (!*s || *s == '\n' || *s == '\r' || *s == '#') return nullptr;
  size_t n = 0;
  while (*s && *s != ' ' && *s != '\t' && *s != '\n' && *s != '\r') {
    if (n + 1 < size) buf[n++] = *s;
    s++;
  }
  buf[n] = 0;
  return buf;
}
bool number(const char *&s, int &v, int lo, int hi, bool keepOk) {
  char b[16];
  if (!token(s, b, sizeof(b))) return false;
  if (keepOk && !strcmp(b, "-")) {
    v = KEEP;
    return true;
  }
  char *e;
  long x = strtol(b, &e, 10);
  if (*e || x < lo || x > hi) return false;
  v = (int)x;
  return true;
}
} // namespace

void Song::write(LineWriter w, void *ctx) const {
  char line[160];
  char *end = line + sizeof(line);
  w(ctx, "seqtrak-song 1");
  snprintf(line, sizeof(line), "bar %d lead %d loop %d", beatsPerBar, lead,
           loop ? 1 : 0);
  w(ctx, line);
  for (uint8_t i = 0; i < kLanes; i++) {
    snprintf(line, sizeof(line), "lane %d %s %d %d", i + 1,
             kLaneKindNames[lanes[i].kind], lanes[i].channel + 1, lanes[i].cc);
    w(ctx, line);
  }
  for (uint8_t s = 0; s < kScenes; s++) {
    const Scene &sc = scenes[s];
    char *p = line;
    put(p, end, "scene %d pat", s + 1);
    for (uint8_t t = 0; t < kTracks; t++) {
      putKeep(p, end, sc.pattern[t] < 0 ? -1 : sc.pattern[t] + 1);
    }
    putStr(p, end, " mute");
    for (uint8_t t = 0; t < kTracks; t++) putKeep(p, end, sc.mute[t]);
    putStr(p, end, " solo");
    putKeep(p, end, sc.solo);
    w(ctx, line);
  }
  for (uint8_t r = 0; r < length; r++) {
    const Row &row = rows[r];
    char *p = line;
    put(p, end, "row %d", r + 1);
    put(p, end, " scene %d", row.scene + 1);
    put(p, end, " bars %d", row.bars);
    put(p, end, " rep %d", row.repeats);
    for (uint8_t i = 0; i < kLanes; i++) {
      put(p, end, " l%d", i + 1);
      putKeep(p, end, row.lanes[i].from);
      putKeep(p, end, row.lanes[i].to);
      put(p, end, " %d", row.lanes[i].shape);
    }
    w(ctx, line);
  }
}

bool Song::parseLine(const char *s) {
  char key[16];
  if (!token(s, key, sizeof(key))) return true; // blank or comment
  int v;
  if (!strcmp(key, "seqtrak-song")) {
    return number(s, v, 1, 1, false);
  }
  if (!strcmp(key, "bar")) {
    char k[16];
    while (token(s, k, sizeof(k))) {
      if (!strcmp(k, "lead") && number(s, v, 0, 23, false)) {
        lead = (uint8_t)v;
      } else if (!strcmp(k, "loop") && number(s, v, 0, 1, false)) {
        loop = v != 0;
      } else {
        char *e;
        long x = strtol(k, &e, 10);
        if (*e || x < 1 || x > 8) return false;
        beatsPerBar = (uint8_t)x;
      }
    }
    return true;
  }
  if (!strcmp(key, "lane")) {
    int i, ch, cc;
    char kind[8];
    if (!number(s, i, 1, kLanes, false) || !token(s, kind, sizeof(kind)) ||
        !number(s, ch, 1, 16, false) || !number(s, cc, 0, 127, false)) {
      return false;
    }
    Lane &l = lanes[i - 1];
    l.kind = LANE_OFF;
    for (uint8_t k = 0; k < LANE_KINDS; k++) {
      if (!strcmp(kind, kLaneKindNames[k])) l.kind = k;
    }
    l.channel = (uint8_t)(ch - 1);
    l.cc = (uint8_t)cc;
    return true;
  }
  if (!strcmp(key, "scene")) {
    int n;
    char k[8];
    if (!number(s, n, 1, kScenes, false)) return false;
    Scene &sc = scenes[n - 1];
    sc.clear();
    while (token(s, k, sizeof(k))) {
      if (!strcmp(k, "pat")) {
        for (uint8_t t = 0; t < kTracks; t++) {
          if (!number(s, v, 1, 6, true)) return false;
          sc.pattern[t] = (int8_t)(v < 0 ? KEEP : v - 1);
        }
      } else if (!strcmp(k, "mute")) {
        for (uint8_t t = 0; t < kTracks; t++) {
          if (!number(s, v, 0, 1, true)) return false;
          sc.mute[t] = (int8_t)v;
        }
      } else if (!strcmp(k, "solo")) {
        if (!number(s, v, 0, kTracks, true)) return false;
        sc.solo = (int8_t)v;
      } else {
        return false;
      }
    }
    return true;
  }
  if (!strcmp(key, "row")) {
    int n;
    char k[8];
    if (!number(s, n, 1, kRows, false)) return false;
    Row &row = rows[n - 1];
    row = Row();
    while (token(s, k, sizeof(k))) {
      if (!strcmp(k, "scene") && number(s, v, 1, kScenes, false)) {
        row.scene = (uint8_t)(v - 1);
      } else if (!strcmp(k, "bars") && number(s, v, 1, 64, false)) {
        row.bars = (uint8_t)v;
      } else if (!strcmp(k, "rep") && number(s, v, 1, 16, false)) {
        row.repeats = (uint8_t)v;
      } else if (k[0] == 'l' && k[1] >= '1' && k[1] < '1' + kLanes && !k[2]) {
        LaneStep &ls = row.lanes[k[1] - '1'];
        int from, to, shape;
        if (!number(s, from, 0, 127, true) || !number(s, to, 0, 127, true) ||
            !number(s, shape, 0, modgen::ENV_SHAPE_LAST - 1, false)) {
          return false;
        }
        ls.from = (int8_t)from;
        ls.to = (int8_t)to;
        ls.shape = (uint8_t)shape;
      } else {
        return false;
      }
    }
    if (n > length) length = (uint8_t)n;
    return true;
  }
  return false;
}

// --- Engine --------------------------------------------------------------------

void Engine::start() {
  for (uint8_t t = 0; t < kTracks; t++) {
    sentPattern_[t] = KEEP;
    sentMute_[t] = KEEP;
  }
  sentSolo_ = KEEP;
  for (int &v : lastSent_) v = -1;
  playing_ = true;
  finished_ = false;
  uint8_t first = cued_ >= 0 && cued_ < song_.length ? (uint8_t)cued_ : 0;
  cued_ = -1;
  enterRow(first, true);
  tick_ = -1;
}

void Engine::stop() { playing_ = false; }

void Engine::cue(uint8_t row) {
  if (row < song_.length) cued_ = row;
}

int Engine::nextRow() const {
  if (row_ + 1 < song_.length) return row_ + 1;
  return song_.loop ? 0 : -1;
}

void Engine::sendScene(uint8_t scene) {
  if (scene >= kScenes) return;
  const Scene &sc = song_.scenes[scene];
  uint8_t msg[seqtrak::MAX_MESSAGE];
  for (uint8_t t = 0; t < kTracks; t++) {
    int8_t p = sc.pattern[t];
    if (p >= 0 && p != sentPattern_[t]) {
      uint8_t d = (uint8_t)p;
      size_t n = seqtrak::parameterChange(
          msg, seqtrak::trackGeneral(t, seqtrak::TRACK_PATTERN_SELECT), &d, 1);
      out_.sysex(msg, n);
      sentPattern_[t] = p;
    }
    int8_t m = sc.mute[t];
    if (m >= 0 && m != sentMute_[t]) {
      out_.message({(uint8_t)(0xB0 | t), 23, (uint8_t)(m ? 127 : 0)});
      sentMute_[t] = m;
    }
  }
  if (sc.solo >= 0 && sc.solo != sentSolo_) {
    uint8_t d = (uint8_t)sc.solo;
    size_t n = seqtrak::parameterChange(
        msg, seqtrak::projectGeneral(seqtrak::PROJECT_SOLO_TRACK), &d, 1);
    out_.sysex(msg, n);
    sentSolo_ = sc.solo;
  }
}

void Engine::sendSceneOf(uint8_t row) { sendScene(song_.rows[row].scene); }

void Engine::enterRow(uint8_t r, bool scene) {
  row_ = r;
  repeat_ = 0;
  bar_ = 0;
  if (scene) sendSceneOf(r);
  earlyRow_ = -1;
  const Row &row = song_.rows[r];
  uint32_t length = (uint32_t)row.bars * row.repeats * ticksPerBar();
  for (uint8_t i = 0; i < kLanes; i++) {
    const LaneStep &ls = row.lanes[i];
    laneActive_[i] = song_.lanes[i].kind != LANE_OFF &&
                     (ls.from != KEEP || ls.to != KEEP);
    if (!laneActive_[i]) continue;
    uint16_t current = fades_[i].value();
    uint16_t from = ls.from == KEEP ? current : (uint16_t)(ls.from * 516);
    if (ls.from == KEEP && lastSent_[i] < 0) {
      from = (uint16_t)((ls.to == KEEP ? 0 : ls.to) * 516); // nothing yet
    }
    uint16_t to = ls.to == KEEP ? from : (uint16_t)(ls.to * 516);
    // The value reaches `to` on the row's last tick.
    fades_[i].start(from, to, length > 1 ? length - 1 : 0,
                    (modgen::EnvelopeShape)ls.shape);
    fadeFresh_[i] = true;
  }
}

void Engine::runLanes() {
  for (uint8_t i = 0; i < kLanes; i++) {
    if (!laneActive_[i]) continue;
    if (fadeFresh_[i]) {
      fadeFresh_[i] = false; // the row's first tick sends the start value
    } else {
      fades_[i].Process();
    }
    int v = fades_[i].value() >> 9;
    if (v != lastSent_[i]) {
      const Lane &l = song_.lanes[i];
      out_.message({(uint8_t)(0xB0 | (l.channel & 0x0F)), l.ccNumber(),
                    (uint8_t)v});
      lastSent_[i] = v;
    }
  }
}

void Engine::clock() {
  if (!playing_ || finished_) return;
  const uint16_t tpb = ticksPerBar();
  if (tick_ < 0) {
    tick_ = 0;
  } else if (++tick_ >= tpb) {
    tick_ = 0;
    const Row &row = song_.rows[row_];
    if (cued_ >= 0) {
      uint8_t r = (uint8_t)cued_;
      cued_ = -1;
      enterRow(r, earlyRow_ != r);
    } else if (++bar_ >= row.bars) {
      bar_ = 0;
      if (++repeat_ >= row.repeats) {
        int next = nextRow();
        if (next < 0) {
          finished_ = true; // hold the last scene and lane values
          return;
        }
        enterRow((uint8_t)next, earlyRow_ != next);
      }
    }
  }
  runLanes();
  // Send the coming scene `lead` ticks before the bar line.
  if (song_.lead && tick_ == tpb - song_.lead) {
    const Row &row = song_.rows[row_];
    int next = -1;
    if (cued_ >= 0) {
      next = cued_;
    } else if (bar_ + 1 >= row.bars && repeat_ + 1 >= row.repeats) {
      next = nextRow();
    }
    if (next >= 0 && next != earlyRow_) {
      sendSceneOf((uint8_t)next);
      earlyRow_ = next;
    }
  }
}

} // namespace song
