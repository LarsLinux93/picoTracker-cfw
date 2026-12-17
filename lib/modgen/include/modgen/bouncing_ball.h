// Copyright 2013 Olivier Gillet.
// Copyright 2016 Tim Churches (O_C changes).
//
// From Ornament & Crime (https://github.com/mxmxmx/O_C), which carries
// Mutable Instruments code by Olivier (now Emilie) Gillet.
// Ported to the picoTracker SEQTRAK firmware, 2026.
// From O_C peaks_bouncing_balls.h. Changes: Configure() takes 0..65535
// values directly; the position ceiling is fixed at 32767; the 64-bit
// position is kept.
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
// 
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
// 
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
// THE SOFTWARE.
// 
// See http://creativecommons.org/licenses/MIT/ for more information.
//
// SPDX-License-Identifier: MIT
//
// Bouncing ball: a ball dropped (or thrown) on each trigger, falling under
// gravity and losing energy at each bounce. Output is its height.
#pragma once
#include <stdint.h>
#include "modgen/dsp.h"
#include "modgen/envelope.h"
#include "modgen/resources.h"

namespace modgen {

class BouncingBall {
public:
  BouncingBall() { Init(); }
  void Init() {
    initial_amplitude_ = 65535L << 14;
    gravity_ = 40;
    bounce_loss_ = 4095;
    initial_velocity_ = 0;
    retrigger_bounces_ = 0;
    bounces_since_trigger_ = 0;
    retrigger_ = false;
    hard_reset_ = true;
    velocity_ = 0;
    position_ = 0;
  }
  // Returns the height, 0..32767.
  int32_t Process(uint8_t control) {
    const int64_t kMaxPos = 32767;
    if (retrigger_bounces_ && bounces_since_trigger_ >= retrigger_bounces_) {
      retrigger_ = true;
      bounces_since_trigger_ = 0;
    }
    if ((control & CONTROL_GATE_RISING) || retrigger_) {
      retrigger_ = false;
      if (hard_reset_) {
        velocity_ = initial_velocity_;
        position_ = initial_amplitude_;
      } else {
        velocity_ += initial_velocity_;
        if (velocity_ > initial_velocity_) velocity_ = initial_velocity_;
      }
    }
    velocity_ -= gravity_;
    position_ += velocity_;
    if (position_ <= 0) {
      ++bounces_since_trigger_;
      position_ = 0;
      velocity_ = -(velocity_ >> 12) * bounce_loss_;
    }
    if (position_ > (kMaxPos << 15)) {
      position_ = kMaxPos << 15;
      velocity_ = -(velocity_ >> 12) * bounce_loss_;
    }
    return static_cast<int32_t>(position_ >> 15);
  }
  // 0 = strongest gravity (fast), 65535 = weakest (slow)
  void set_gravity(uint16_t gravity) {
    gravity_ = Interpolate88(lut_gravity, gravity);
  }
  // 0 = no loss, 65535 = most loss
  void set_bounce_loss(uint16_t bounce_loss) {
    uint32_t b = bounce_loss;
    b = b * b >> 16;
    bounce_loss_ = 4095 - (b >> 4);
  }
  void set_initial_amplitude(uint16_t a) {
    initial_amplitude_ = static_cast<int32_t>(a) << 14;
  }
  void set_initial_velocity(int16_t v) {
    initial_velocity_ = static_cast<int32_t>(v) << 4;
  }
  // Re-throw after this many bounces (0 = never)
  void set_retrigger_bounces(uint8_t n) { retrigger_bounces_ = n; }
  void set_hard_reset(bool h) { hard_reset_ = h; }

private:
  int32_t gravity_;
  int32_t bounce_loss_;
  int32_t initial_amplitude_;
  int32_t initial_velocity_;
  int32_t velocity_;
  int64_t position_;
  int32_t retrigger_bounces_;
  int32_t bounces_since_trigger_;
  bool hard_reset_;
  bool retrigger_;
};

} // namespace modgen
