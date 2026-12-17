// Copyright 2011 Emilie Gillet.
//
// Author: Emilie Gillet (emilie.o.gillet@gmail.com)
// From midipal (https://github.com/pichenettes/midipal).
// Ported to the picoTracker SEQTRAK firmware, 2026.
// Port of notes.h/.cc and the scale tables of resources/lookup_tables.py
//   (generated the same way: each pitch class maps to the nearest scale note,
//   the lower one on a tie)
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
// Functions for processing notes.
#pragma once
#include <stdint.h>

namespace midifx {

struct Note {
  uint8_t note;   // 0..11
  uint8_t octave;
};

Note FactorizeMidiNote(uint8_t note);
// Transposes, unless the result would leave 0..127 (then unchanged).
uint8_t Transpose(uint8_t note, int8_t by);
// Moves a note onto the scale. root 0..23 (12..23 = the same roots spelled
// with flats), scale 0..kNumScales-1.
uint8_t Constraint(uint8_t note, uint8_t root, uint8_t scale);

static const uint8_t kNumScales = 25;
extern const uint8_t kScales[kNumScales][12];
extern const char *const kScaleNames[kNumScales];
// "C", "C#", ... "B", then "C", "Db", ... "B" (midipal's 24 roots)
extern const char *const kRootNames[24];

// avrlib helpers
inline uint8_t U8U8MulShift8(uint8_t a, uint8_t b) {
  return (uint8_t)(((uint16_t)a * b) >> 8);
}
inline int16_t S16S8MulShift8(int16_t a, int8_t b) {
  return (int16_t)(((int32_t)a * b) >> 8);
}
inline int16_t Clip(int16_t v, int16_t lo, int16_t hi) {
  return v < lo ? lo : (v > hi ? hi : v);
}

// Small random generator (stands in for avrlib's Random). Seedable, so tests
// are repeatable.
class Random {
public:
  static void Seed(uint32_t s) { state_ = s ? s : 1; }
  static uint8_t GetByte() {
    state_ ^= state_ << 13;
    state_ ^= state_ >> 17;
    state_ ^= state_ << 5;
    return (uint8_t)(state_ >> 24);
  }

private:
  static uint32_t state_;
};

} // namespace midifx
