// Copyright 2013 Olivier Gillet.
//
// From Ornament & Crime (https://github.com/mxmxmx/O_C), which carries
// Mutable Instruments code by Olivier (now Emilie) Gillet.
// Ported to the picoTracker SEQTRAK firmware, 2026.
// From O_C peaks_multistage_envelope.cpp: see envelope.h.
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
// Multistage envelope.
#include "modgen/envelope.h"
#include "modgen/dsp.h"
#include "modgen/resources.h"

namespace modgen {

const char *const kEnvShapeLabels[ENV_SHAPE_LAST] = {
    "Lin", "Expo", "Quart", "Sine", "Plat", "Cliff",
    "Gate", "BigDip", "MedDip", "LitDip", "Fold"};

void MultistageEnvelope::Init() {
  for (uint16_t i = 0; i <= kMaxNumSegments; ++i) level_[i] = 0;
  for (uint16_t i = 0; i < kMaxNumSegments; ++i) {
    time_[i] = 0;
    shape_[i] = ENV_SHAPE_LINEAR;
  }
  attack_shape_ = ENV_SHAPE_QUARTIC;
  decay_shape_ = ENV_SHAPE_EXPONENTIAL;
  release_shape_ = ENV_SHAPE_EXPONENTIAL;
  max_loops_ = 0;
  loop_counter_ = 0;
  honour_falling_gate_ = false;
  attack_reset_behaviour_ = RESET_BEHAVIOUR_NULL;
  decay_release_reset_behaviour_ = RESET_BEHAVIOUR_SEGMENT_PHASE;
  segment_ = 0;
  set_adsr(0, 12, 16384, 24);
  segment_ = num_segments_;
  phase_ = 0;
  phase_increment_ = 0;
  start_value_ = 0;
  value_ = 0;
}

uint16_t MultistageEnvelope::Process(uint8_t control) {
  if (control & CONTROL_GATE_RISING) {
    if (segment_ == num_segments_) {
      start_value_ = level_[0];
      segment_ = 0;
      phase_ = 0;
      loop_counter_ = 0;
    } else {
      EnvResetBehaviour r = segment_ == 0 ? attack_reset_behaviour_
                                          : decay_release_reset_behaviour_;
      switch (r) {
      case RESET_BEHAVIOUR_SEGMENT_PHASE:
        segment_ = 0;
        phase_ = 0;
        start_value_ = value_;
        break;
      case RESET_BEHAVIOUR_SEGMENT_LEVEL_PHASE:
        segment_ = 0;
        phase_ = 0;
        start_value_ = level_[0];
        break;
      case RESET_BEHAVIOUR_SEGMENT_LEVEL:
        start_value_ = level_[0];
        segment_ = 0;
        break;
      case RESET_BEHAVIOUR_PHASE:
        start_value_ = value_;
        phase_ = 0;
        break;
      default:
        break;
      }
      loop_counter_ = 0;
    }
  } else if ((control & CONTROL_GATE_FALLING) && sustain_point_ &&
             honour_falling_gate_ && segment_ < sustain_point_) {
    start_value_ = value_;
    segment_ = sustain_point_;
    phase_ = 0;
  } else if (phase_ < phase_increment_) {
    // The phase wrapped: the segment is over.
    start_value_ = level_[segment_ + 1];
    ++segment_;
    phase_ = 0;
    if (loop_end_ && segment_ == loop_end_ && (control & CONTROL_GATE)) {
      ++loop_counter_;
      if (!max_loops_ || loop_counter_ < max_loops_) segment_ = loop_start_;
    }
  }

  bool done = segment_ == num_segments_;
  bool sustained =
      sustain_point_ && segment_ == sustain_point_ && (control & CONTROL_GATE);
  if (sustained || done) {
    phase_increment_ = 0;
  } else {
    uint16_t steps = time_[segment_];
    // One step or less: finish on the next step.
    phase_increment_ = steps <= 1 ? 0xffffffffu : 0xffffffffu / steps + 1;
  }

  int32_t a = start_value_;
  int32_t b = level_[segment_ + 1];
  if (done) b = a;
  uint16_t t = Interpolate824(lut_env_shapes[shape_[segment_ < num_segments_
                                                       ? segment_
                                                       : 0]],
                              phase_);
  value_ = a + ((b - a) * (t >> 1) >> 15);
  phase_ += phase_increment_;
  return value_ < 0 ? 0 : static_cast<uint16_t>(value_);
}

} // namespace modgen
