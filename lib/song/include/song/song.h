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
// Song mode for the SEQTRAK, tracker style: time runs top to bottom.
// A song is a chain of rows. Each row is a scene captured from the SEQTRAK
// (the pattern and mute of the 11 tracks, and their volumes), played for
// its length in steps, repeated n times. Scenes are made on the SEQTRAK;
// the picoTracker only chains them and fades tracks in and out.
//
//   row  1 2 3 4 5 6 7 8 9 A B  len  rep
//   01   1 1 . . . . . 1 . . .   1    x4    kick and synth
//   02   1 1 2 2 . . . 1 1 . .   2    x2    hats and synth 2 come in
//
// Fades only concern tracks whose mute changes between neighbouring rows:
// a track muted in the previous row and playing in this one can fade in,
// a track playing here and muted in the next row can fade out. Each such
// track has its own fade length in bars, or 0 = cut (full volume at once).
// A fade moves the track volume (CC 7) between 0 and the volume captured
// with the row.
//
// The engine follows MIDI clock (24 ticks per quarter note, 6 per step).
// The SEQTRAK switches patterns as soon as it gets a Pattern Select
// (hardware check H5), so the next row's scene goes out `lead` ticks before
// the row starts.
//
// Plain C++, no hardware code; PC tests in test/.
#pragma once
#include "midifx/message.h"
#include <stddef.h>
#include <stdint.h>

namespace song {

static const uint8_t kTracks = 11;
static const uint8_t kRows = 64;
static const uint8_t kPatterns = 6;
static const uint8_t kStepsPerBar = 16;
static const uint8_t kMaxSteps = 128; // the SEQTRAK's longest pattern: 8 bars
static const uint8_t kMaxRepeats = 64;
static const uint8_t kMaxFadeBars = 16;
static const uint8_t kTicksPerStep = 6;

struct Row {
  uint8_t pattern[kTracks] = {}; // 0..5 = pattern 1..6
  uint16_t muted = 0;            // bit t: track t muted
  uint8_t volume[kTracks];       // 0..127, captured with the scene
  uint8_t steps = 16;            // length of one pass, 1..128 steps
  uint8_t repeats = 1;           // 1..kMaxRepeats
  uint8_t fadeIn[kTracks] = {};  // bars, 0 = cut in at full volume
  uint8_t fadeOut[kTracks] = {}; // bars, 0 = cut out

  Row() {
    for (uint8_t &v : volume) v = 100; // the Data List default
  }
  bool isMuted(uint8_t t) const { return (muted >> t) & 1; }
  uint32_t ticks() const {
    return (uint32_t)steps * kTicksPerStep * repeats;
  }
};

// What the SEQTRAK is playing, as read back from it (LIVE row)
struct Snapshot {
  uint8_t pattern[kTracks] = {};
  uint16_t muted = 0;
  uint8_t volume[kTracks];
  uint8_t patternSteps[kTracks][kPatterns]; // step count of every pattern
  Snapshot() {
    for (uint8_t &v : volume) v = 100;
    for (auto &t : patternSteps)
      for (uint8_t &s : t) s = 16;
  }
  // Scene length: the longest selected pattern of the playing tracks (all
  // tracks if every one is muted), at most kMaxSteps
  uint8_t sceneSteps() const;
  // A row with this scene, its length detected, 1 repeat, no fades
  Row toRow() const;
};

struct Song {
  uint8_t lead = 1;   // ticks before the row starts to send its scene
  bool loop = true;   // after the last row, back to the first
  uint8_t length = 0; // rows in use, 0..kRows
  Row rows[kRows];

  void init();
  // Put `row` in before position `at` (at == length: at the end)
  bool insert(uint8_t at, const Row &row);
  bool remove(uint8_t at);
  // Swap a row with its neighbour (d = -1 up, +1 down)
  bool move(uint8_t at, int d);

  // The rows before and after `r` in playing order (with loop), or -1
  int prev(uint8_t r) const;
  int next(uint8_t r) const;
  // Tracks that can fade in at row r (muted in the previous row, playing
  // here) and fade out (playing here, muted in the next row): bit masks
  uint16_t fadeInTracks(uint8_t r) const;
  uint16_t fadeOutTracks(uint8_t r) const;

  // Text file format, one line at a time (see README).
  typedef void (*LineWriter)(void *ctx, const char *line);
  void write(LineWriter w, void *ctx) const;
  // Call init(), then parseLine() for each line. Returns false for a line
  // it doesn't understand (it is skipped).
  bool parseLine(const char *line);
};

class Output {
public:
  virtual ~Output() {}
  virtual void sysex(const uint8_t *bytes, size_t length) = 0;
  virtual void message(const midifx::Msg &m) = 0;
};

class Engine {
public:
  Engine(Song &song, Output &out) : song_(song), out_(out) {}

  // Transport, from the MIDI clock source
  void start();
  void stop();
  void clock();

  // Jump to a row when the current pass of the scene ends (or start there)
  void cue(uint8_t row);
  int cued() const { return cued_; }
  // Send a row's scene now (audition while stopped)
  void sendRow(uint8_t row);

  bool playing() const { return playing_; }
  bool finished() const { return finished_; }
  uint8_t row() const { return row_; }
  uint8_t repeat() const;
  uint32_t tickInRow() const { return tick_ < 0 ? 0 : (uint32_t)tick_; }
  // Last volume sent to a track, or -1
  int volumeSent(uint8_t t) const { return t < kTracks ? volume_[t] : -1; }

private:
  void enter(uint8_t r);
  void sendScene(uint8_t r, bool zeroFadeIns);
  void restoreVolumes(uint8_t r);
  void runFades();
  int upcoming() const; // row after this one: cue, next, or -1
  void sendVolume(uint8_t t, int v);

  Song &song_;
  Output &out_;
  bool playing_ = false;
  bool finished_ = false;
  uint8_t row_ = 0;
  int32_t tick_ = -1; // tick in the row; -1 = before the first clock
  int cued_ = -1;
  int earlyRow_ = -1; // row whose scene went out before its start
  int8_t sentPattern_[kTracks];
  int8_t sentMute_[kTracks];
  int volume_[kTracks];
  uint16_t fadingIn_ = 0, fadingOut_ = 0; // tracks fading in this row
};

} // namespace song
