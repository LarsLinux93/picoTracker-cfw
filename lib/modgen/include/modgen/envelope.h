// Copyright 2013 Olivier Gillet.
//
// From Ornament & Crime (https://github.com/mxmxmx/O_C), which carries
// Mutable Instruments code by Olivier (now Emilie) Gillet.
// Ported to the picoTracker SEQTRAK firmware, 2026.
// From O_C peaks_multistage_envelope.h/.cpp ("Piqued"). Changes: segment
// times are counted in steps (the picoTracker uses MIDI clock ticks) instead
// of the lut_env_increments rate table; time multipliers, amplitude sampling
// and the preview renderers are gone; Process() returns 0..32767.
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
#pragma once
#include <stdint.h>

namespace modgen {

enum EnvelopeShape {
  ENV_SHAPE_LINEAR, ENV_SHAPE_EXPONENTIAL, ENV_SHAPE_QUARTIC, ENV_SHAPE_SINE,
  ENV_SHAPE_PLATEAU, ENV_SHAPE_CLIFF, ENV_SHAPE_GATE, ENV_SHAPE_BIG_DIPPER,
  ENV_SHAPE_MEDIUM_DIPPER, ENV_SHAPE_LITTLE_DIPPER, ENV_SHAPE_SINEFOLD,
  ENV_SHAPE_LAST
};
extern const char *const kEnvShapeLabels[ENV_SHAPE_LAST];

enum EnvResetBehaviour {
  RESET_BEHAVIOUR_NULL,
  RESET_BEHAVIOUR_SEGMENT_PHASE,
  RESET_BEHAVIOUR_SEGMENT_LEVEL_PHASE,
  RESET_BEHAVIOUR_SEGMENT_LEVEL,
  RESET_BEHAVIOUR_PHASE,
  RESET_BEHAVIOUR_LAST
};

// Gate flags for Process() (peaks_gate_processor.h)
enum GateFlags {
  CONTROL_GATE = 1,
  CONTROL_GATE_RISING = 2,
  CONTROL_GATE_FALLING = 4,
};

const uint16_t kMaxNumSegments = 8;

class MultistageEnvelope {
public:
  MultistageEnvelope() { Init(); }
  void Init();
  // One step. Returns 0..32767.
  uint16_t Process(uint8_t control);

  // Times are in steps; 0 jumps straight to the segment's end level.
  void set_adsr(uint16_t attack, uint16_t decay, uint16_t sustain,
                uint16_t release) {
    num_segments_ = 3;
    sustain_point_ = 2;
    level_[0] = 0;
    level_[1] = 32767;
    level_[2] = sustain;
    level_[3] = 0;
    set_times(attack, decay, release, 0);
    shape_[0] = attack_shape_;
    shape_[1] = decay_shape_;
    shape_[2] = release_shape_;
    loop_start_ = loop_end_ = 0;
    clampSegment();
  }
  // Attack-decay; loops between loop_start and loop_end while the gate is
  // high when loop_end is non-zero.
  void set_ad(uint16_t attack, uint16_t decay, uint16_t loop_start,
              uint16_t loop_end) {
    num_segments_ = 2;
    sustain_point_ = 0;
    level_[0] = 0;
    level_[1] = 32767;
    level_[2] = 0;
    set_times(attack, decay, 0, 0);
    shape_[0] = attack_shape_;
    shape_[1] = decay_shape_;
    loop_start_ = loop_start;
    loop_end_ = loop_end;
    clampSegment();
  }
  void set_ar(uint16_t attack, uint16_t release) {
    num_segments_ = 2;
    sustain_point_ = 1;
    level_[0] = 0;
    level_[1] = 32767;
    level_[2] = 0;
    set_times(attack, release, 0, 0);
    shape_[0] = attack_shape_;
    shape_[1] = release_shape_;
    loop_start_ = loop_end_ = 0;
    clampSegment();
  }
  void set_attack_shape(EnvelopeShape s) { attack_shape_ = s; }
  void set_decay_shape(EnvelopeShape s) { decay_shape_ = s; }
  void set_release_shape(EnvelopeShape s) { release_shape_ = s; }
  void set_attack_reset_behaviour(EnvResetBehaviour r) {
    attack_reset_behaviour_ = r;
  }
  void set_decay_release_reset_behaviour(EnvResetBehaviour r) {
    decay_release_reset_behaviour_ = r;
  }
  // Release from the current level as soon as the gate falls, even during
  // the attack.
  void set_honour_falling_gate(bool h) { honour_falling_gate_ = h; }
  void set_max_loops(uint8_t n) { max_loops_ = n; }

  bool done() const { return segment_ == num_segments_; }
  uint16_t segment() const { return segment_; }

private:
  void set_times(uint16_t a, uint16_t b, uint16_t c, uint16_t d) {
    time_[0] = a;
    time_[1] = b;
    time_[2] = c;
    time_[3] = d;
  }
  void clampSegment() {
    if (segment_ > num_segments_) {
      segment_ = 0;
      phase_ = 0;
      value_ = 0;
    }
  }

  int16_t level_[kMaxNumSegments + 1];
  uint16_t time_[kMaxNumSegments];
  EnvelopeShape shape_[kMaxNumSegments];
  int16_t segment_;
  int16_t start_value_;
  int16_t value_;
  uint32_t phase_;
  uint32_t phase_increment_;
  uint16_t num_segments_;
  uint16_t sustain_point_;
  uint16_t loop_start_;
  uint16_t loop_end_;
  uint8_t max_loops_;
  uint8_t loop_counter_;
  bool honour_falling_gate_;
  EnvResetBehaviour attack_reset_behaviour_;
  EnvResetBehaviour decay_release_reset_behaviour_;
  EnvelopeShape attack_shape_;
  EnvelopeShape decay_shape_;
  EnvelopeShape release_shape_;
};

} // namespace modgen
