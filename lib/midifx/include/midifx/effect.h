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
// The interface every MIDI effect implements.
//
// Effects are clocked by MIDI clock: tick() is called 24 times per quarter
// note while the transport runs (between start() and stop()). process() gets
// every channel message routed to the effect; an effect forwards what it
// doesn't handle, so effects can be chained.
//
// Parameters are small integers with a name and range, so a generic menu can
// edit any effect and a preset file can store it as a list of numbers.
#pragma once
#include "midifx/message.h"

namespace midifx {

struct ParamInfo {
  const char *name;           // short, for a small screen ("Dir", "Oct")
  int16_t min, max;
  int16_t initial;
  const char *const *labels;  // one per value from min, or nullptr: a number
};

class Effect {
public:
  static const uint8_t kMaxParams = 12;

  virtual ~Effect() {}
  virtual const char *name() const = 0;

  uint8_t numParams() const { return numParams_; }
  const ParamInfo &paramInfo(uint8_t i) const { return params_[i]; }
  int16_t get(uint8_t i) const { return i < numParams_ ? values_[i] : 0; }
  // Clamps to the range, then lets the effect react to the change.
  void set(uint8_t i, int16_t value);
  // Text of a parameter's value ("Up", "1/16", "-3") into out.
  void format(uint8_t i, char *out, uint8_t size) const;

  virtual void process(const Msg &m, Sink &out) = 0;
  virtual void tick(Sink &out) { (void)out; }
  virtual void start(Sink &out) { (void)out; }
  virtual void stop(Sink &out) { reset(out); }
  // Release every note the effect is holding or has scheduled.
  virtual void reset(Sink &out) { (void)out; }

protected:
  // Call from the constructor with a static table.
  void setParams(const ParamInfo *params, uint8_t count);
  virtual void changed(uint8_t i) { (void)i; }

  int16_t values_[kMaxParams] = {};

private:
  const ParamInfo *params_ = nullptr;
  uint8_t numParams_ = 0;
};

// Clock divisions used by midipal: MIDI clock ticks per step, and their
// labels, from 2 bars (2/1) down to 1/96 (midipal app.cc, strings.py).
static const uint8_t kNumDivisions = 17;
extern const uint8_t kTicksPerStep[kNumDivisions];
extern const char *const kDivisionLabels[kNumDivisions];

} // namespace midifx
