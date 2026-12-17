// Copyright 2026 the picoTracker SEQTRAK firmware authors.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Fade: a ramp from one value to another over a number of steps, along one
// of the envelope shapes. retarget() starts a new ramp from wherever the
// current one is, so a change of target never jumps.
#pragma once
#include <stdint.h>
#include "modgen/dsp.h"
#include "modgen/envelope.h"
#include "modgen/resources.h"

namespace modgen {

class Fade {
public:
  // Jump to a value and stop there.
  void set(uint16_t value) {
    from_ = to_ = value_ = value;
    phase_ = 0;
    increment_ = 0;
  }
  // Ramp from the current value to `to` over `steps` steps (0 = jump).
  void retarget(uint16_t to, uint32_t steps, EnvelopeShape shape) {
    start(value_, to, steps, shape);
  }
  void start(uint16_t from, uint16_t to, uint32_t steps, EnvelopeShape shape) {
    from_ = value_ = from;
    to_ = to;
    shape_ = shape < ENV_SHAPE_LAST ? shape : ENV_SHAPE_LINEAR;
    phase_ = 0;
    if (steps == 0) {
      value_ = to;
      increment_ = 0;
    } else {
      increment_ = 0xffffffffu / steps + 1;
    }
  }
  // One step; returns the new value.
  uint16_t Process() {
    if (!increment_) return value_;
    uint32_t next = phase_ + increment_;
    if (next < phase_) {  // wrapped: the ramp is over
      value_ = to_;
      increment_ = 0;
      return value_;
    }
    phase_ = next;
    uint16_t t = Interpolate824(lut_env_shapes[shape_], phase_);
    int32_t a = from_, b = to_;
    value_ = static_cast<uint16_t>(a + ((b - a) * int32_t(t >> 1) >> 15));
    return value_;
  }
  bool active() const { return increment_ != 0; }
  uint16_t value() const { return value_; }
  uint16_t target() const { return to_; }

private:
  uint16_t from_ = 0, to_ = 0, value_ = 0;
  EnvelopeShape shape_ = ENV_SHAPE_LINEAR;
  uint32_t phase_ = 0, increment_ = 0;
};

} // namespace modgen
