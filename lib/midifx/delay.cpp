// Copyright 2011 Emilie Gillet.
//
// Author: Emilie Gillet (emilie.o.gillet@gmail.com)
// From midipal (https://github.com/pichenettes/midipal).
// Ported to the picoTracker SEQTRAK firmware, 2026.
// Port of apps/delay.cc: see effects.h. The internal clock and note-clock
//   modes are gone; the router supplies the clock.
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
// Delay app.
#include "midifx/effects.h"
#include "midifx/notes.h"

namespace midifx {

namespace {

const uint8_t velocity_factor[16] = {31,  60,  87,  112, 134, 155, 174, 191,
                                     206, 219, 230, 239, 246, 251, 253, 255};

// midipal factory settings: 1/4, 4 repeats, velocity 10, no transposition
const ParamInfo kParams[] = {
    {"Div", 0, kNumDivisions - 1, 8, kDivisionLabels},
    {"Repeats", 0, 32, 4, nullptr},
    {"Velocity", 0, 15, 10, nullptr},
    {"Transpose", -24, 24, 0, nullptr},
    {"Doppler", -63, 63, 0, nullptr},
};

} // namespace

Delay::Delay() {
  setParams(kParams, sizeof(kParams) / sizeof(kParams[0]));
  changed(VELOCITY);
}

void Delay::process(const Msg &m, Sink &out) {
  out.emit(m);
  if (m.isNoteOn()) {
    ScheduleEchoes(m.channel(), m.data1, m.data2, values_[REPEATS]);
  } else if (m.isNoteOff()) {
    ScheduleEchoes(m.channel(), m.data1, 0, values_[REPEATS]);
  }
}

// SendEchoes()
void Delay::tick(Sink &out) {
  uint8_t current = scheduler_.root();
  while (current) {
    const SchedulerEntry &entry = scheduler_.entry(current);
    if (entry.when) {
      break;
    }
    if (entry.note != kSchedZombieSlot) {
      if (entry.velocity == 0) {
        out.emit(Msg::noteOff(entry.channel, entry.note));
      } else {
        out.emit(Msg::noteOn(entry.channel, entry.note, entry.velocity));
      }
      ScheduleEchoes(entry.channel, entry.note, entry.velocity, entry.tag);
    }
    current = entry.next;
  }
  scheduler_.Tick();
}

void Delay::reset(Sink &out) {
  // Send the note offs still pending, drop the rest.
  uint8_t current = scheduler_.root();
  while (current) {
    const SchedulerEntry &entry = scheduler_.entry(current);
    if (entry.note != kSchedZombieSlot && entry.velocity == 0) {
      out.emit(Msg::noteOff(entry.channel, entry.note));
    }
    current = entry.next;
  }
  scheduler_.Init();
}

void Delay::ScheduleEchoes(uint8_t channel, uint8_t note, uint8_t velocity,
                           uint8_t num_taps) {
  if (num_taps == 0) {
    return;
  }
  int8_t doppler_iterations = values_[REPEATS] - num_taps;
  if (doppler_iterations < 0) {
    doppler_iterations = 0;
  }
  int16_t delay = kTicksPerStep[values_[DIVISION]];
  int8_t doppler = (int8_t)values_[DOPPLER];
  for (uint8_t i = 0; i < doppler_iterations && doppler; ++i) {
    delay += S16S8MulShift8(delay, (int8_t)(doppler << 1));
  }
  uint8_t min_velocity_value = velocity > 0 ? 1 : 0;
  velocity = U8U8MulShift8(velocity, velocity_factor_reverse_log_);
  if (velocity < min_velocity_value) {
    velocity = min_velocity_value;
  }
  note = Transpose(note, (int8_t)values_[TRANSPOSE]);
  scheduler_.Schedule(channel, note, velocity, (uint8_t)Clip(delay, 1, 255),
                      num_taps - 1);
}

void Delay::changed(uint8_t i) {
  (void)i;
  velocity_factor_reverse_log_ = velocity_factor[values_[VELOCITY]];
}

} // namespace midifx
