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
// pattern, mute and solo choices for the 11 tracks) for a number of bars,
// repeated n times, with up to 4 automation lanes (a CC or a track volume)
// that jump or fade during the row.
//
//   row  scene  bars  repeats  lane 1      lane 2
//   1    A      4     2        0 -> 127    -          intro, filter opens
//   2    B      8     1        127         64 -> 100
//
// The engine follows MIDI clock (24 ticks per quarter note). The SEQTRAK
// switches patterns as soon as it gets a Pattern Select (hardware check
// H5), so the next row's scene is sent `lead` ticks before the bar line.
// The SEQTRAK has no SysEx for its own scenes or song (Data List), so a
// scene here is our own record of the patterns to select.
//
// Plain C++, no hardware code; PC tests in test/.
#pragma once
#include "midifx/message.h"
#include "modgen/fade.h"
#include <stddef.h>
#include <stdint.h>

namespace song {

static const uint8_t kTracks = 11;
static const uint8_t kScenes = 16;
static const uint8_t kRows = 64;
static const uint8_t kLanes = 4;
static const int8_t KEEP = -1; // leave as it is

struct Scene {
  int8_t pattern[kTracks]; // 0..5 = pattern 1..6, KEEP
  int8_t mute[kTracks];    // 0 = off, 1 = on, KEEP
  int8_t solo;             // 0 = off, 1..11 = track, KEEP
  void clear();
};

enum LaneKind : uint8_t { LANE_OFF, LANE_CC, LANE_VOLUME, LANE_KINDS };
extern const char *const kLaneKindNames[LANE_KINDS];

struct Lane {
  uint8_t kind = LANE_OFF;
  uint8_t channel = 0; // 0..15; for LANE_VOLUME the track's channel
  uint8_t cc = 102;    // LANE_CC only
  uint8_t ccNumber() const { return kind == LANE_VOLUME ? 7 : cc; }
};

// One lane in one row: from -> to over the whole row (all repeats).
// from KEEP = carry on from the current value; to KEEP = stay at from.
// Both KEEP: the lane sends nothing in this row.
struct LaneStep {
  int8_t from = KEEP;
  int8_t to = KEEP;
  uint8_t shape = 0; // modgen::EnvelopeShape
};

struct Row {
  uint8_t scene = 0;   // 0..kScenes-1
  uint8_t bars = 4;    // 1..64
  uint8_t repeats = 1; // 1..16
  LaneStep lanes[kLanes];
};

struct Song {
  uint8_t beatsPerBar = 4; // quarter notes per bar, 1..8
  uint8_t lead = 1;        // ticks before the bar line to send the scene
  bool loop = true;        // after the last row, back to the first
  uint8_t length = 1;      // rows in use, 1..kRows
  Lane lanes[kLanes];
  Scene scenes[kScenes];
  Row rows[kRows];

  void init();
  bool insertRow(uint8_t at); // copy of the row at `at`, inserted after it
  bool deleteRow(uint8_t at);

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

  // Jump to a row at the next bar line (or at start when stopped).
  void cue(uint8_t row);
  int cued() const { return cued_; }
  // Send a scene now (for auditioning while stopped).
  void sendScene(uint8_t scene);

  bool playing() const { return playing_; }
  bool finished() const { return finished_; }
  uint8_t row() const { return row_; }
  uint8_t repeat() const { return repeat_; }
  uint8_t bar() const { return bar_; }
  uint16_t tickInBar() const { return tick_ < 0 ? 0 : (uint16_t)tick_; }
  // Last value sent on a lane, or -1.
  int laneValue(uint8_t lane) const {
    return lane < kLanes ? lastSent_[lane] : -1;
  }

private:
  uint16_t ticksPerBar() const { return (uint16_t)(24 * song_.beatsPerBar); }
  int nextRow() const; // -1 = end
  void enterRow(uint8_t r, bool scene);
  void sendSceneOf(uint8_t row);
  void runLanes();

  Song &song_;
  Output &out_;
  bool playing_ = false;
  bool finished_ = false;
  uint8_t row_ = 0;
  uint8_t repeat_ = 0;
  uint8_t bar_ = 0;
  int16_t tick_ = -1;     // tick in the bar; -1 = before the first clock
  int cued_ = -1;
  int earlyRow_ = -1;      // row whose scene went out before the bar line
  bool laneActive_[kLanes] = {};
  bool fadeFresh_[kLanes] = {};
  modgen::Fade fades_[kLanes];
  int lastSent_[kLanes] = {-1, -1, -1, -1};
  int8_t sentPattern_[kTracks];
  int8_t sentMute_[kTracks];
  int8_t sentSolo_ = KEEP;
};

} // namespace song
