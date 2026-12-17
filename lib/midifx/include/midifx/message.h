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
// A MIDI channel message as it flows through the effects, and the interface
// effects send their output to.
#pragma once
#include <stdint.h>

namespace midifx {

struct Msg {
  uint8_t status; // 0x80..0xEF: type in the high nibble, channel 0..15 low
  uint8_t data1;
  uint8_t data2;

  uint8_t type() const { return status & 0xF0; }
  uint8_t channel() const { return status & 0x0F; }
  bool isNoteOn() const { return type() == 0x90 && data2 > 0; }
  bool isNoteOff() const {
    return type() == 0x80 || (type() == 0x90 && data2 == 0);
  }
  bool isNote() const { return type() == 0x80 || type() == 0x90; }

  static Msg noteOn(uint8_t ch, uint8_t note, uint8_t vel) {
    return {(uint8_t)(0x90 | (ch & 0x0F)), note, vel};
  }
  static Msg noteOff(uint8_t ch, uint8_t note) {
    return {(uint8_t)(0x80 | (ch & 0x0F)), note, 0};
  }
  // Number of data bytes for this message's type (1 or 2).
  uint8_t dataBytes() const {
    return (type() == 0xC0 || type() == 0xD0) ? 1 : 2;
  }
};

// Where an effect sends what it produces.
class Sink {
public:
  virtual ~Sink() {}
  virtual void emit(const Msg &m) = 0;
};

static const uint8_t kHoldPedal = 64; // CC 64, sustain

} // namespace midifx
