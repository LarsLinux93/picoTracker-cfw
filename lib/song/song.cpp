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
//
// Song mode for the SEQTRAK: a list of rows, each playing a scene (a set of
#include "song/song.h"
#include "seqtrak/sysex.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace song {

static const uint32_t kTicksPerBar = (uint32_t)kStepsPerBar * kTicksPerStep;

// --- Snapshot ------------------------------------------------------------------

uint8_t Snapshot::sceneSteps() const {
  uint8_t longest = 0;
  bool allMuted = (muted & ((1u << kTracks) - 1)) == ((1u << kTracks) - 1);
  for (uint8_t t = 0; t < kTracks; t++) {
    if (!allMuted && ((muted >> t) & 1)) continue;
    uint8_t s = patternSteps[t][pattern[t] % kPatterns];
    if (s > longest) longest = s;
  }
  if (longest < 1) longest = 1;
  return longest > kMaxSteps ? kMaxSteps : longest;
}

Row Snapshot::toRow() const {
  Row r;
  memcpy(r.pattern, pattern, sizeof(r.pattern));
  r.muted = muted;
  memcpy(r.volume, volume, sizeof(r.volume));
  r.steps = sceneSteps();
  return r;
}

// --- Song ----------------------------------------------------------------------

void Song::init() {
  lead = 1;
  loop = true;
  length = 0;
  for (Row &r : rows) r = Row();
}

bool Song::insert(uint8_t at, const Row &row) {
  if (length >= kRows || at > length) return false;
  for (uint8_t i = length; i > at; i--) rows[i] = rows[i - 1];
  rows[at] = row;
  length++;
  return true;
}

bool Song::remove(uint8_t at) {
  if (at >= length) return false;
  for (uint8_t i = at; i + 1 < length; i++) rows[i] = rows[i + 1];
  length--;
  rows[length] = Row();
  return true;
}

bool Song::move(uint8_t at, int d) {
  int to = (int)at + d;
  if (at >= length || to < 0 || to >= length) return false;
  Row tmp = rows[at];
  rows[at] = rows[to];
  rows[to] = tmp;
  return true;
}

int Song::prev(uint8_t r) const {
  if (r >= length) return -1;
  if (r > 0) return r - 1;
  return loop ? length - 1 : -1;
}

int Song::next(uint8_t r) const {
  if (r >= length) return -1;
  if (r + 1 < length) return r + 1;
  return loop ? 0 : -1;
}

uint16_t Song::fadeInTracks(uint8_t r) const {
  int p = prev(r);
  if (p < 0) return 0;
  return (uint16_t)(rows[p].muted & ~rows[r].muted & ((1u << kTracks) - 1));
}

uint16_t Song::fadeOutTracks(uint8_t r) const {
  int n = next(r);
  if (n < 0) return 0;
  return (uint16_t)(~rows[r].muted & rows[n].muted & ((1u << kTracks) - 1));
}

// --- Text format ---------------------------------------------------------------
//
//   seqtrak-song 2
//   lead 1 loop 1
//   row 11111111111 00000001111 steps 16 rep 4 vol 100,100,... in 0,... out 0,...
//
// The two strings after "row" are the pattern (1..6) and mute (0/1) of the
// 11 tracks; vol, in and out are 11 numbers each.

namespace {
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
bool number(const char *&s, int &v, int lo, int hi) {
  char b[16];
  if (!token(s, b, sizeof(b))) return false;
  char *e;
  long x = strtol(b, &e, 10);
  if (*e || x < lo || x > hi) return false;
  v = (int)x;
  return true;
}
// "a,b,c,..." with kTracks numbers in lo..hi
bool list(const char *&s, uint8_t *out, int lo, int hi) {
  char b[64];
  if (!token(s, b, sizeof(b))) return false;
  const char *p = b;
  for (uint8_t t = 0; t < kTracks; t++) {
    char *e;
    long x = strtol(p, &e, 10);
    if (e == p || x < lo || x > hi) return false;
    out[t] = (uint8_t)x;
    if (t + 1 < kTracks) {
      if (*e != ',') return false;
      p = e + 1;
    } else if (*e) {
      return false;
    }
  }
  return true;
}
void putList(char *&p, char *end, const char *key, const uint8_t *v) {
  if (p < end) p += snprintf(p, (size_t)(end - p), " %s ", key);
  for (uint8_t t = 0; t < kTracks && p < end; t++) {
    p += snprintf(p, (size_t)(end - p), t ? ",%d" : "%d", v[t]);
  }
  if (p > end) p = end;
}
} // namespace

void Song::write(LineWriter w, void *ctx) const {
  char line[200];
  char *end = line + sizeof(line);
  w(ctx, "seqtrak-song 2");
  snprintf(line, sizeof(line), "lead %d loop %d", lead, loop ? 1 : 0);
  w(ctx, line);
  for (uint8_t r = 0; r < length; r++) {
    const Row &row = rows[r];
    char pat[kTracks + 1], mute[kTracks + 1];
    for (uint8_t t = 0; t < kTracks; t++) {
      pat[t] = (char)('1' + row.pattern[t]);
      mute[t] = row.isMuted(t) ? '1' : '0';
    }
    pat[kTracks] = mute[kTracks] = 0;
    char *p = line;
    p += snprintf(p, (size_t)(end - p), "row %s %s steps %d rep %d", pat, mute,
                  row.steps, row.repeats);
    putList(p, end, "vol", row.volume);
    putList(p, end, "in", row.fadeIn);
    putList(p, end, "out", row.fadeOut);
    w(ctx, line);
  }
}

bool Song::parseLine(const char *s) {
  char key[16];
  if (!token(s, key, sizeof(key))) return true; // blank or comment
  int v;
  if (!strcmp(key, "seqtrak-song")) {
    return number(s, v, 2, 2);
  }
  if (!strcmp(key, "lead")) {
    if (!number(s, v, 0, 23)) return false;
    lead = (uint8_t)v;
    char k[8];
    while (token(s, k, sizeof(k))) {
      if (strcmp(k, "loop") || !number(s, v, 0, 1)) return false;
      loop = v != 0;
    }
    return true;
  }
  if (!strcmp(key, "row")) {
    if (length >= kRows) return false;
    Row row;
    char pat[16], mute[16], k[8];
    if (!token(s, pat, sizeof(pat)) || !token(s, mute, sizeof(mute)) ||
        strlen(pat) != kTracks || strlen(mute) != kTracks) {
      return false;
    }
    for (uint8_t t = 0; t < kTracks; t++) {
      if (pat[t] < '1' || pat[t] > '0' + kPatterns) return false;
      if (mute[t] != '0' && mute[t] != '1') return false;
      row.pattern[t] = (uint8_t)(pat[t] - '1');
      if (mute[t] == '1') row.muted |= (uint16_t)(1u << t);
    }
    while (token(s, k, sizeof(k))) {
      if (!strcmp(k, "steps") && number(s, v, 1, kMaxSteps)) {
        row.steps = (uint8_t)v;
      } else if (!strcmp(k, "rep") && number(s, v, 1, kMaxRepeats)) {
        row.repeats = (uint8_t)v;
      } else if (!strcmp(k, "vol") && list(s, row.volume, 0, 127)) {
      } else if (!strcmp(k, "in") && list(s, row.fadeIn, 0, kMaxFadeBars)) {
      } else if (!strcmp(k, "out") && list(s, row.fadeOut, 0, kMaxFadeBars)) {
      } else {
        return false;
      }
    }
    rows[length++] = row;
    return true;
  }
  return false;
}

// --- Engine --------------------------------------------------------------------

void Engine::start() {
  for (uint8_t t = 0; t < kTracks; t++) {
    sentPattern_[t] = -1;
    sentMute_[t] = -1;
    volume_[t] = -1;
  }
  fadingIn_ = fadingOut_ = 0;
  finished_ = false;
  earlyRow_ = -1;
  if (song_.length == 0) {
    playing_ = false;
    return;
  }
  playing_ = true;
  uint8_t first = cued_ >= 0 && cued_ < song_.length ? (uint8_t)cued_ : 0;
  cued_ = -1;
  enter(first);
  tick_ = -1;
}

void Engine::stop() { playing_ = false; }

void Engine::cue(uint8_t row) {
  if (row < song_.length) cued_ = row;
}

uint8_t Engine::repeat() const {
  uint32_t pass = (uint32_t)song_.rows[row_].steps * kTicksPerStep;
  return (uint8_t)(tickInRow() / pass);
}

int Engine::upcoming() const {
  return cued_ >= 0 ? cued_ : song_.next(row_);
}

void Engine::sendVolume(uint8_t t, int v) {
  if (v == volume_[t]) return;
  out_.message({(uint8_t)(0xB0 | t), 7, (uint8_t)v});
  volume_[t] = v;
}

// Pattern Select and mute (CC 23) of the tracks that change. With
// zeroFadeIns, the tracks that will fade in get volume 0 first, while they
// are still muted.
void Engine::sendScene(uint8_t r, bool zeroFadeIns) {
  const Row &row = song_.rows[r];
  if (zeroFadeIns) {
    uint16_t in = song_.fadeInTracks(r);
    for (uint8_t t = 0; t < kTracks; t++) {
      if (((in >> t) & 1) && row.fadeIn[t]) sendVolume(t, 0);
    }
  }
  uint8_t msg[seqtrak::MAX_MESSAGE];
  for (uint8_t t = 0; t < kTracks; t++) {
    int8_t p = (int8_t)row.pattern[t];
    if (p != sentPattern_[t]) {
      uint8_t d = (uint8_t)p;
      size_t n = seqtrak::parameterChange(
          msg, seqtrak::trackGeneral(t, seqtrak::TRACK_PATTERN_SELECT), &d, 1);
      out_.sysex(msg, n);
      sentPattern_[t] = p;
    }
    int8_t m = row.isMuted(t) ? 1 : 0;
    if (m != sentMute_[t]) {
      out_.message({(uint8_t)(0xB0 | t), 23, (uint8_t)(m ? 127 : 0)});
      sentMute_[t] = m;
    }
  }
}

void Engine::sendRow(uint8_t r) {
  if (r >= song_.length) return;
  sendScene(r, false);
  restoreVolumes(r);
}

// Tracks whose volume we changed and that don't fade in now get the row's
// volume back
void Engine::restoreVolumes(uint8_t r) {
  const Row &row = song_.rows[r];
  for (uint8_t t = 0; t < kTracks; t++) {
    if ((fadingIn_ >> t) & 1) continue;
    if (volume_[t] >= 0) sendVolume(t, row.volume[t]);
  }
}

void Engine::enter(uint8_t r) {
  const Row &row = song_.rows[r];
  row_ = r;
  uint16_t in = song_.fadeInTracks(r), out = song_.fadeOutTracks(r);
  fadingIn_ = fadingOut_ = 0;
  for (uint8_t t = 0; t < kTracks; t++) {
    if (((in >> t) & 1) && row.fadeIn[t]) fadingIn_ |= (uint16_t)(1u << t);
    if (((out >> t) & 1) && row.fadeOut[t]) fadingOut_ |= (uint16_t)(1u << t);
  }
  if (earlyRow_ != r) sendScene(r, true);
  earlyRow_ = -1;
  restoreVolumes(r);
}

void Engine::runFades() {
  if (!(fadingIn_ | fadingOut_)) return;
  const Row &row = song_.rows[row_];
  uint32_t total = row.ticks();
  uint32_t tick = tickInRow();
  for (uint8_t t = 0; t < kTracks; t++) {
    bool in = (fadingIn_ >> t) & 1, out = (fadingOut_ >> t) & 1;
    if (!in && !out) continue;
    // level = num / den of the captured volume, the lower of both fades
    uint32_t num = 1, den = 1;
    if (in) {
      uint32_t len = row.fadeIn[t] * kTicksPerBar;
      if (len > total) len = total;
      if (len > 1 && tick < len - 1) { // full on the fade's last tick
        num = tick;
        den = len - 1;
      }
    }
    if (out) {
      uint32_t len = row.fadeOut[t] * kTicksPerBar;
      if (len > total) len = total;
      uint32_t start = total - len;
      if (tick >= start && len > 0) {
        // reaches 0 on the row's last tick
        uint32_t n = total - 1 - tick, d = len > 1 ? len - 1 : 1;
        if (n * den < num * d) {
          num = n;
          den = d;
        }
      }
    }
    // At full level, leave a volume we never touched alone
    if (num == den && volume_[t] < 0) continue;
    sendVolume(t, (int)((row.volume[t] * num + den / 2) / den));
  }
}

void Engine::clock() {
  if (!playing_ || finished_) return;
  const Row &row = song_.rows[row_];
  uint32_t pass = (uint32_t)row.steps * kTicksPerStep;
  if (tick_ < 0) {
    tick_ = 0;
  } else {
    tick_++;
    bool atPass = (uint32_t)tick_ % pass == 0;
    if ((uint32_t)tick_ >= row.ticks() || (cued_ >= 0 && atPass)) {
      int next = upcoming();
      cued_ = -1;
      if (next < 0) {
        finished_ = true; // hold the last scene
        return;
      }
      tick_ = 0;
      enter((uint8_t)next);
    }
  }
  runFades();
  // Send the coming scene `lead` ticks before it starts
  if (song_.lead) {
    const Row &cur = song_.rows[row_];
    uint32_t p = (uint32_t)cur.steps * kTicksPerStep;
    uint32_t startsAt = cued_ >= 0 ? ((uint32_t)tick_ / p + 1) * p : cur.ticks();
    int next = upcoming();
    if (next >= 0 && next != earlyRow_ && startsAt >= song_.lead &&
        (uint32_t)tick_ == startsAt - song_.lead) {
      sendScene((uint8_t)next, true);
      earlyRow_ = next;
    }
  }
}

} // namespace song
