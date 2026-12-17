// Copyright 2011 Emilie Gillet.
//
// Author: Emilie Gillet (emilie.o.gillet@gmail.com)
// From midipal (https://github.com/pichenettes/midipal).
// Ported to the picoTracker SEQTRAK firmware, 2026.
// Port of notes.cc: see notes.h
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
#include "midifx/notes.h"

namespace midifx {

uint32_t Random::state_ = 0x1234567;

const uint8_t kScales[kNumScales][12] = {
    { 0,  1,  2,  3,  4,  5,  6,  7,  8,  9, 10, 11}, // Chromatic
    { 0,  0,  2,  2,  4,  5,  5,  7,  7,  9,  9, 11}, // Ionian
    { 0,  0,  2,  3,  3,  5,  5,  7,  7,  9, 10, 10}, // Dorian
    { 0,  1,  1,  3,  3,  5,  5,  7,  8,  8, 10, 10}, // Phrygian
    { 0,  0,  2,  2,  4,  4,  6,  7,  7,  9,  9, 11}, // Lydian
    { 0,  0,  2,  2,  4,  5,  5,  7,  7,  9, 10, 10}, // Mixolydian
    { 0,  0,  2,  3,  3,  5,  5,  7,  8,  8, 10, 10}, // Aeolian
    { 0,  1,  1,  3,  3,  5,  6,  6,  8,  8, 10, 10}, // Locrian
    { 0,  0,  3,  3,  4,  4,  7,  7,  7,  9, 10, 10}, // Blues maj
    { 0,  0,  3,  3,  3,  5,  6,  7,  7, 10, 10, 10}, // Blues min
    { 0,  0,  2,  2,  4,  4,  7,  7,  7,  9,  9,  9}, // Pent maj
    { 0,  0,  3,  3,  3,  5,  5,  7,  7, 10, 10, 10}, // Pent min
    { 0,  1,  1,  4,  4,  5,  5,  7,  8,  8, 11, 11}, // Bhairav
    { 0,  1,  1,  4,  4,  4,  6,  7,  8,  8, 11, 11}, // Shri
    { 0,  1,  1,  3,  3,  5,  5,  7,  7, 10, 10, 11}, // Rupavati
    { 0,  1,  1,  3,  3,  6,  6,  7,  8,  8, 11, 11}, // Todi
    { 0,  0,  2,  2,  4,  5,  5,  5,  9,  9, 10, 11}, // Rageshri
    { 0,  0,  2,  3,  3,  5,  5,  7,  7,  9, 10, 10}, // Kaafi
    { 0,  0,  2,  2,  5,  5,  5,  7,  7,  9,  9,  9}, // Megh
    { 0,  0,  3,  3,  3,  5,  5,  8,  8,  8, 10, 10}, // Malkauns
    { 0,  0,  3,  3,  4,  4,  6,  6,  8,  8, 10, 10}, // Deepak
    { 0,  1,  1,  3,  4,  5,  5,  7,  8,  8, 10, 10}, // Folk
    { 0,  1,  1,  1,  5,  5,  5,  7,  8,  8,  8,  8}, // Japanese
    { 0,  1,  1,  3,  3,  3,  7,  7,  8,  8,  8,  8}, // Gamelan
    { 0,  0,  2,  2,  4,  4,  6,  6,  8,  8, 10, 10}, // Whole tone
};

const char *const kScaleNames[kNumScales] = {"Chromatic", "Ionian", "Dorian", "Phrygian", "Lydian", "Mixolydian", "Aeolian", "Locrian", "Blues maj", "Blues min", "Pent maj", "Pent min", "Bhairav", "Shri", "Rupavati", "Todi", "Rageshri", "Kaafi", "Megh", "Malkauns", "Deepak", "Folk", "Japanese", "Gamelan", "Whole tone"};

const char *const kRootNames[24] = {
    "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B",
    "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"};

Note FactorizeMidiNote(uint8_t note) {
  Note n;
  n.note = note;
  n.octave = 0;
  while (n.note >= 12) {
    n.note -= 12;
    ++n.octave;
  }
  return n;
}

uint8_t Transpose(uint8_t note, int8_t by) {
  if (by < 0) {
    if (note >= -by) {
      note += by;
    }
  } else {
    if (note < 127 - by) {
      note += by;
    }
  }
  return note;
}

uint8_t Constraint(uint8_t note, uint8_t root, uint8_t scale) {
  // Root notes 12-24 are just 0-12 with b instead of #.
  if (root >= 12) {
    root -= 12;
  }
  if (scale >= kNumScales) {
    scale = 0;
  }
  // Transpose back in C.
  note -= root;
  if (note > 127) {
    note += 12;
  }
  // Constraint to scale.
  Note n = FactorizeMidiNote(note);
  n.note = kScales[scale][n.note];
  note = n.octave * 12 + n.note;
  note += root;
  if (note > 127) {
    note -= 12;
  }
  return note;
}

} // namespace midifx
