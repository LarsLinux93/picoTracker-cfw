// Copyright 2011 Emilie Gillet.
//
// Author: Emilie Gillet (emilie.o.gillet@gmail.com)
// From midipal (https://github.com/pichenettes/midipal).
// Ported to the picoTracker SEQTRAK firmware, 2026.
// Port of apps/chord_memory.cc: see effects.h. midipal's record mode (click
//   while editing) is the Record parameter here; the channel filter is the
//   router's.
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
// Chord memory app.
#include "midifx/effects.h"

namespace midifx {

namespace {

const char *const kOffOn[] = {"Off", "On"};
const ParamInfo kParams[] = {
    {"Record", 0, 1, 0, kOffOn},
};

// midipal factory chord: C minor 7 (C4 Eb4 G4 Bb4)
const uint8_t kFactoryChord[] = {60, 63, 67, 70};

} // namespace

ChordMemory::ChordMemory() {
  setParams(kParams, sizeof(kParams) / sizeof(kParams[0]));
  setChord(kFactoryChord, sizeof(kFactoryChord));
}

void ChordMemory::setChord(const uint8_t *notes, uint8_t count) {
  if (count > kMaxChordNotes) {
    count = kMaxChordNotes;
  }
  for (uint8_t i = 0; i < count; i++) {
    chord_[i] = notes[i] & 0x7F;
  }
  num_notes_ = count;
}

void ChordMemory::changed(uint8_t i) {
  // OnClick(): entering record mode clears the chord
  if (i == RECORD && values_[RECORD]) {
    num_notes_ = 0;
  }
}

void ChordMemory::PlayChord(uint8_t type, uint8_t channel, uint8_t note,
                            uint8_t velocity, Sink &out) {
  if (num_notes_ == 0) {
    out.emit({(uint8_t)(type | channel), note, velocity});
  } else {
    for (uint8_t i = 0; i < num_notes_; ++i) {
      int16_t n = note;
      n += chord_[i] - chord_[0];
      while (n < 0) {
        n += 12;
      }
      while (n > 127) {
        n -= 12;
      }
      out.emit({(uint8_t)(type | channel), static_cast<uint8_t>(n), velocity});
    }
  }
}

void ChordMemory::process(const Msg &m, Sink &out) {
  uint8_t ch = m.channel();
  if (m.isNoteOn()) {
    if (values_[RECORD]) {
      chord_[num_notes_++] = m.data1;
      // Rotate buffer of recorded notes to avoid overflow ; but do not
      // touch the first note.
      if (num_notes_ == kMaxChordNotes) {
        for (uint8_t i = 1; i < kMaxChordNotes - 1; ++i) {
          chord_[i] = chord_[i + 1];
        }
        num_notes_ = kMaxChordNotes - 1;
      }
      out.emit(m);
    } else {
      PlayChord(0x90, ch, m.data1, m.data2, out);
    }
  } else if (m.isNoteOff()) {
    if (values_[RECORD]) {
      out.emit(Msg::noteOff(ch, m.data1));
    } else {
      PlayChord(0x80, ch, m.data1, 0, out);
    }
  } else if (m.type() == 0xA0) {
    if (values_[RECORD]) {
      out.emit(m);
    } else {
      PlayChord(0xA0, ch, m.data1, m.data2, out);
    }
  } else {
    out.emit(m);
  }
}

} // namespace midifx
