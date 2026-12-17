// Copyright 2011 Emilie Gillet.
//
// Author: Emilie Gillet (emilie.o.gillet@gmail.com)
// From midipal (https://github.com/pichenettes/midipal).
// Ported to the picoTracker SEQTRAK firmware, 2026.
// Port of apps/arpeggiator.cc: see effects.h. The internal clock, idle
//   timeout and note-clock modes are gone; the router supplies the clock.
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
// Arpeggiator app.
#include "midifx/effects.h"
#include "midifx/notes.h"

namespace midifx {

namespace {

const char *const kDirections[] = {"Up", "Down", "Up&Dn", "Random", "Played",
                                   "Chord"};
const char *const kOffOn[] = {"Off", "On"};

// lut_res_arpeggiator_patterns (resources/lookup_tables.py): 'o' = play
const uint16_t kPatterns[22] = {
    21845, 62965, 46517, 54741, 43861, 22869, 38293, 2313,
    37449, 21065, 18761, 54553, 27499, 23387, 30583, 28087,
    22359, 28527, 30431, 43281, 28609, 53505,
};

// midipal factory settings: Up, 1 octave, pattern 1, 16 steps, 1/16, 1/32
const ParamInfo kParams[] = {
    {"Dir", 0, 5, 0, kDirections},
    {"Oct", 1, 4, 1, nullptr},
    {"Pattern", 1, 22, 1, nullptr},
    {"Length", 1, 16, 16, nullptr},
    {"Div", 0, kNumDivisions - 1, 12, kDivisionLabels},
    {"Duration", 0, kNumDivisions - 1, 14, kDivisionLabels},
    {"Latch", 0, 1, 0, kOffOn},
};

} // namespace

Arpeggiator::Arpeggiator() {
  setParams(kParams, sizeof(kParams) / sizeof(kParams[0]));
  changed(DIVISION);
}

void Arpeggiator::process(const Msg &m, Sink &out) {
  if (m.isNoteOn()) {
    channel_ = m.channel();
    if (values_[LATCH] && !recording_) {
      note_stack_.Clear();
      recording_ = 1;
    }
    note_stack_.NoteOn(m.data1, m.data2);
  } else if (m.isNoteOff()) {
    if (ignore_note_off_messages_) {
      return;
    }
    if (!values_[LATCH]) {
      note_stack_.NoteOff(m.data1);
    } else {
      if (m.data1 == note_stack_.most_recent_note().note) {
        recording_ = 0;
      }
    }
  } else if (m.type() == 0xB0 && m.data1 == kHoldPedal) {
    if (ignore_note_off_messages_ && !m.data2) {
      // Pedal was released, kill all pending arpeggios.
      note_stack_.Clear();
    }
    ignore_note_off_messages_ = m.data2;
  } else {
    out.emit(m); // forward everything except notes and the hold pedal
  }
}

void Arpeggiator::SendNote(uint8_t note, uint8_t velocity, Sink &out) {
  velocity = velocity & 0x7f;
  if (scheduler_.Remove(note, 0)) {
    out.emit(Msg::noteOff(channel_, note));
  }
  // Send a note on and schedule a note off later.
  out.emit(Msg::noteOn(channel_, note, velocity));
  scheduler_.Schedule(channel_, note, 0,
                      kTicksPerStep[values_[DURATION]] - 1);
}

void Arpeggiator::tick(Sink &out) {
  if (!running_) {
    return;
  }
  ++tick_;

  scheduler_.Due([&](const SchedulerEntry &e) {
    out.emit(e.velocity ? Msg::noteOn(e.channel, e.note, e.velocity)
                        : Msg::noteOff(e.channel, e.note));
  });
  scheduler_.Tick();

  if (tick_ >= midi_clock_prescaler_) {
    tick_ = 0;
    uint16_t pattern = kPatterns[values_[PATTERN] - 1];
    uint8_t has_arpeggiator_note = (bitmask_ & pattern) ? 255 : 0;
    if (note_stack_.size() && has_arpeggiator_note) {
      if (values_[DIRECTION] != CHORD) {
        StepArpeggio();

        const NoteEntry *arpeggio_note = &note_stack_.sorted_note(current_step_);
        if (values_[DIRECTION] == AS_PLAYED) {
          arpeggio_note = &note_stack_.played_note(current_step_);
        }
        uint8_t note = arpeggio_note->note;
        uint8_t velocity = arpeggio_note->velocity;
        note += 12 * current_octave_;
        while (note > 127) {
          note -= 12;
        }
        SendNote(note, velocity, out);
      } else {
        for (uint8_t i = 0; i < note_stack_.size(); ++i) {
          const NoteEntry *chord_note = &note_stack_.sorted_note(i);
          SendNote(chord_note->note, chord_note->velocity, out);
        }
      }
    }
    bitmask_ <<= 1;
    if (bitmask_ == (1 << values_[LENGTH]) || bitmask_ == 0) {
      bitmask_ = 1;
    }
  }
}

void Arpeggiator::start(Sink &out) {
  (void)out;
  running_ = 1;
  bitmask_ = 1;
  tick_ = midi_clock_prescaler_ - 1;
  current_direction_ = (values_[DIRECTION] == DOWN ? -1 : 1);
  current_octave_ = 127;
  recording_ = 0;
}

void Arpeggiator::stop(Sink &out) {
  running_ = 0;
  FlushQueue(out);
}

void Arpeggiator::reset(Sink &out) {
  FlushQueue(out);
  note_stack_.Clear();
  recording_ = 0;
  ignore_note_off_messages_ = 0;
}

// app.cc FlushQueue: send everything still scheduled (note offs) at once.
void Arpeggiator::FlushQueue(Sink &out) {
  while (scheduler_.size()) {
    scheduler_.Due([&](const SchedulerEntry &e) {
      out.emit(e.velocity ? Msg::noteOn(e.channel, e.note, e.velocity)
                          : Msg::noteOff(e.channel, e.note));
    });
    scheduler_.Tick();
  }
}

void Arpeggiator::StartArpeggio() {
  if (current_direction_ == 1) {
    current_octave_ = 0;
    current_step_ = 0;
  } else {
    current_step_ = note_stack_.size() - 1;
    current_octave_ = values_[OCTAVES] - 1;
  }
}

void Arpeggiator::StepArpeggio() {
  if (current_octave_ == 127) {
    StartArpeggio();
    return;
  }

  uint8_t num_notes = note_stack_.size();
  int8_t num_octaves = values_[OCTAVES];
  if (values_[DIRECTION] == RANDOM) {
    uint8_t random_byte = Random::GetByte();
    current_octave_ = random_byte & 0xf;
    current_step_ = (random_byte & 0xf0) >> 4;
    while (current_octave_ >= num_octaves) {
      current_octave_ -= num_octaves;
    }
    while (current_step_ >= num_notes) {
      current_step_ -= num_notes;
    }
  } else {
    current_step_ += current_direction_;
    uint8_t change_octave = 0;
    if (current_step_ >= num_notes) {
      current_step_ = 0;
      change_octave = 1;
    } else if (current_step_ < 0) {
      current_step_ = num_notes - 1;
      change_octave = 1;
    }
    if (change_octave) {
      current_octave_ += current_direction_;
      if (current_octave_ >= num_octaves || current_octave_ < 0) {
        if (values_[DIRECTION] == UP_DOWN) {
          current_direction_ = -current_direction_;
          StartArpeggio();
          if (num_notes > 1 || num_octaves > 1) {
            StepArpeggio();
          }
        } else {
          StartArpeggio();
        }
      }
    }
  }
}

void Arpeggiator::changed(uint8_t i) {
  midi_clock_prescaler_ = kTicksPerStep[values_[DIVISION]];
  if (i == DIRECTION) {
    // When changing the arpeggio direction, reset the pattern.
    current_direction_ = (values_[DIRECTION] == DOWN ? -1 : 1);
    StartArpeggio();
  }
  if (i == LATCH && values_[LATCH] == 0) {
    // When disabling latch mode, clear the note stack.
    note_stack_.Clear();
    recording_ = 0;
  }
}

} // namespace midifx
