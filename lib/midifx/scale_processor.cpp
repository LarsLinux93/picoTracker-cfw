// Copyright 2011 Emilie Gillet.
//
// Author: Emilie Gillet (emilie.o.gillet@gmail.com)
// From midipal (https://github.com/pichenettes/midipal).
// Ported to the picoTracker SEQTRAK firmware, 2026.
// Port of apps/scale_processor.cc and note_map.h: see effects.h. Notes
//   keep the channel they came in on.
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
// Scale processor app.
#include "midifx/effects.h"
#include "midifx/notes.h"
#include <string.h>

namespace midifx {

namespace {

const char *const kRoots[25] = {
    "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B", "C",
    "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B", "Auto"};
const char *const kVoiceModes[] = {"Off", "Mirror", "Altern", "Track",
                                   "Random"};

// midipal factory settings: root C, Ionian, no transposition, voice 1 an
// octave down, voice 2 off
const ParamInfo kParams[] = {
    {"Root", 0, 24, 0, kRoots},
    {"Scale", 0, kNumScales - 1, 1, kScaleNames},
    {"Transpose", -24, 24, 0, nullptr},
    {"Voice 1", -24, 24, -12, nullptr},
    {"Voice 2", 0, 4, 0, kVoiceModes},
};

} // namespace

ScaleProcessor::ScaleProcessor() {
  setParams(kParams, sizeof(kParams) / sizeof(kParams[0]));
  memset(note_map_, 0xff, sizeof(note_map_));
}

void ScaleProcessor::Put(uint8_t note, uint8_t value) {
  uint8_t index = 0xff;
  for (uint8_t i = 0; i < kNoteMapSize; ++i) {
    if (note_map_[i].note == note) {
      index = i;
      break;
    }
  }
  if (index == 0xff) {
    for (uint8_t i = 0; i < kNoteMapSize; ++i) {
      if (note_map_[i].note == 0xff) {
        index = i;
        break;
      }
    }
  }
  if (index == 0xff) {
    index = 0;
  }
  note_map_[index].note = note;
  note_map_[index].value = value;
}

ScaleProcessor::NoteMapEntry *ScaleProcessor::Find(uint8_t note) {
  for (uint8_t i = 0; i < kNoteMapSize; ++i) {
    if (note_map_[i].note == note) {
      return &note_map_[i];
    }
  }
  return nullptr;
}

void ScaleProcessor::process(const Msg &m, Sink &out) {
  if (m.isNoteOn()) {
    note_stack_.NoteOn(m.data1, m.data2);
    lowest_note_ = FactorizeMidiNote(note_stack_.sorted_note(0).note).note;
    ProcessNoteMessage(0x90, m.channel(), m.data1, m.data2, out);
  } else if (m.isNoteOff()) {
    note_stack_.NoteOff(m.data1);
    ProcessNoteMessage(0x80, m.channel(), m.data1, m.data2, out);
  } else if (m.type() == 0xA0) {
    ProcessNoteMessage(0xA0, m.channel(), m.data1, m.data2, out);
  } else {
    // Forward everything except notes and polyphonic aftertouch.
    out.emit(m);
  }
}

void ScaleProcessor::reset(Sink &out) {
  (void)out; // the router releases the notes that were sent
  note_stack_.Clear();
  memset(note_map_, 0xff, sizeof(note_map_));
  previous_note_ = 0;
  flip_ = 0;
}

void ScaleProcessor::ProcessNoteMessage(uint8_t message, uint8_t channel,
                                        uint8_t note, uint8_t velocity,
                                        Sink &out) {
  uint8_t root = (uint8_t)values_[ROOT];
  uint8_t scale = (uint8_t)values_[SCALE];
  int8_t voice_1 = (int8_t)values_[VOICE_1];
  uint8_t voice_2 = (uint8_t)values_[VOICE_2];
  uint8_t status = message | channel;

  note = Transpose(note, (int8_t)values_[TRANSPOSE]);
  if (root == kDynamicRoot) {
    // Dynamic root mode.
    if (message == 0x90) {
      Put(note, Constraint(note, lowest_note_, scale));
    }
    NoteMapEntry *entry = Find(note);
    if (entry) {
      out.emit({status, entry->value, velocity});
      if (voice_1) {
        out.emit({status, Transpose(entry->value, voice_1), velocity});
      }
    }
    return;
  }

  // Static root.
  out.emit({status, Constraint(note, root, scale), velocity});
  if (voice_1) {
    out.emit({status, Constraint(Transpose(note, voice_1), root, scale),
              velocity});
  }
  if (voice_2) {
    if (message == 0x90) {
      if (previous_note_ == 0) {
        voice_2_note_ = note;
      } else {
        int16_t voice_2_note = voice_2_note_;
        int16_t delta = static_cast<int16_t>(note) - previous_note_;
        switch (voice_2) {
        case MIRROR:
          voice_2_note -= delta;
          break;
        case ALTERNATE:
          flip_ ^= 1;
          voice_2_note += flip_ ? delta : -delta;
          break;
        case TRACK:
          voice_2_note += U8U8MulShift8(Random::GetByte(), 5) - 2;
          break;
        case RANDOM:
          voice_2_note = static_cast<int16_t>(note) +
                         U8U8MulShift8(Random::GetByte(), 14) - 7;
          break;
        }
        while (voice_2_note > static_cast<int16_t>(note) + 24) {
          voice_2_note -= 12;
        }
        while (voice_2_note < static_cast<int16_t>(note) - 24) {
          voice_2_note += 12;
        }
        voice_2_note_ = (uint8_t)Clip(voice_2_note, 0, 127);
      }
      previous_note_ = note;
      voice_2_note_ = Constraint(voice_2_note_, root, scale);
      Put(note, voice_2_note_);
    }
    NoteMapEntry *entry = Find(note);
    if (entry) {
      out.emit({status, entry->value, velocity});
      if (message == 0x80) {
        entry->note = 0xff;
      }
    }
  }
}

} // namespace midifx
