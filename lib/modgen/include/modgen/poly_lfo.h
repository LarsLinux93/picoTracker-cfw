// Copyright 2013 Olivier Gillet, 2015, 2016 Patrick Dowling and Tim Churches
//
// From Ornament & Crime (https://github.com/mxmxmx/O_C), which carries
// Mutable Instruments code by Olivier (now Emilie) Gillet.
// Ported to the picoTracker SEQTRAK firmware, 2026.
// From O_C frames_poly_lfo.h/.cpp ("Quadraturia"). Changes: Render() takes
// the phase increment, so the caller sets the rate (the picoTracker drives
// it from MIDI clock); tap-tempo sync, pattern predictor, frequency ranges
// and preview removed; the cross-channel AM no longer reads before the first
// channel.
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
// Poly LFO: four LFOs from one phasor. Shape morphs through 17 waveforms,
// shape spread gives each output a different shape, spread offsets their
// phases, coupling lets each output bend its neighbour's phase, and B/C/D can
// run at ratios of A with XOR and AM between them.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace modgen {

const size_t kPolyLfoChannels = 4;

enum PolyLfoFreqMultipliers {
  POLYLFO_FREQ_MULT_BY16, POLYLFO_FREQ_MULT_BY15, POLYLFO_FREQ_MULT_BY14,
  POLYLFO_FREQ_MULT_BY13, POLYLFO_FREQ_MULT_BY12, POLYLFO_FREQ_MULT_BY11,
  POLYLFO_FREQ_MULT_BY10, POLYLFO_FREQ_MULT_BY9, POLYLFO_FREQ_MULT_BY8,
  POLYLFO_FREQ_MULT_BY7, POLYLFO_FREQ_MULT_BY6, POLYLFO_FREQ_MULT_BY5,
  POLYLFO_FREQ_MULT_BY4, POLYLFO_FREQ_MULT_BY3, POLYLFO_FREQ_MULT_5_OVER_2,
  POLYLFO_FREQ_MULT_BY2, POLYLFO_FREQ_MULT_5_OVER_3,
  POLYLFO_FREQ_MULT_3_OVER_2, POLYLFO_FREQ_MULT_5_OVER_4,
  POLYLFO_FREQ_MULT_NONE, // 19
  POLYLFO_FREQ_MULT_4_OVER_5, POLYLFO_FREQ_MULT_2_OVER_3,
  POLYLFO_FREQ_MULT_3_OVER_5, POLYLFO_FREQ_MULT_1_OVER_2,
  POLYLFO_FREQ_MULT_2_OVER_5, POLYLFO_FREQ_MULT_1_OVER_3,
  POLYLFO_FREQ_MULT_1_OVER_4, POLYLFO_FREQ_MULT_1_OVER_5,
  POLYLFO_FREQ_MULT_1_OVER_6, POLYLFO_FREQ_MULT_1_OVER_7,
  POLYLFO_FREQ_MULT_1_OVER_8, POLYLFO_FREQ_MULT_1_OVER_9,
  POLYLFO_FREQ_MULT_1_OVER_10, POLYLFO_FREQ_MULT_1_OVER_11,
  POLYLFO_FREQ_MULT_1_OVER_12, POLYLFO_FREQ_MULT_1_OVER_13,
  POLYLFO_FREQ_MULT_1_OVER_14, POLYLFO_FREQ_MULT_1_OVER_15,
  POLYLFO_FREQ_MULT_1_OVER_16,
  POLYLFO_FREQ_MULT_LAST // 39
};

extern const int32_t PolyLfoFreqMultNumerators[POLYLFO_FREQ_MULT_LAST];
extern const char *const kPolyLfoFreqMultLabels[POLYLFO_FREQ_MULT_LAST];

class PolyLfo {
public:
  PolyLfo() { Init(); }
  void Init();
  // One step. phase_increment: 2^32 / steps per cycle of output A.
  void Render(uint32_t phase_increment, bool reset_phase);

  inline void set_shape(uint16_t shape) { shape_ = shape; }
  inline void set_shape_spread(uint16_t shape_spread) {
    shape_spread_ = static_cast<int16_t>(shape_spread - 32767) >> 1;
  }
  inline void set_spread(uint16_t spread) {
    if (spread < 32768) {
      int32_t x = spread - 32768;
      int32_t scaled = -(x * x >> 15);
      spread_ = (x + 3 * scaled) >> 2;
    } else {
      spread_ = spread - 32768;
    }
  }
  inline void set_coupling(uint16_t coupling) {
    int32_t x = coupling - 32768;
    int32_t scaled = x * x >> 15;
    scaled = x > 0 ? scaled : -scaled;
    scaled = (x + 3 * scaled) >> 2;
    coupling_ = (scaled >> 4) * 10;
  }
  inline void set_attenuation(uint16_t attenuation) {
    attenuation_ = attenuation;
  }
  inline void set_offset(int16_t offs) { offset_ = offs; }
  inline void set_freq_div_b(PolyLfoFreqMultipliers div) {
    if (div != freq_div_b_) {
      freq_div_b_ = div;
      phase_reset_flag_ = true;
    }
  }
  inline void set_freq_div_c(PolyLfoFreqMultipliers div) {
    if (div != freq_div_c_) {
      freq_div_c_ = div;
      phase_reset_flag_ = true;
    }
  }
  inline void set_freq_div_d(PolyLfoFreqMultipliers div) {
    if (div != freq_div_d_) {
      freq_div_d_ = div;
      phase_reset_flag_ = true;
    }
  }
  inline void set_b_xor_a(uint8_t xor_value) {
    b_xor_a_ = xor_value ? 16 - xor_value : 0;
  }
  inline void set_c_xor_a(uint8_t xor_value) {
    c_xor_a_ = xor_value ? 16 - xor_value : 0;
  }
  inline void set_d_xor_a(uint8_t xor_value) {
    d_xor_a_ = xor_value ? 16 - xor_value : 0;
  }
  inline void set_b_am_by_a(uint8_t am_value) { b_am_by_a_ = (am_value << 1); }
  inline void set_c_am_by_b(uint8_t am_value) { c_am_by_b_ = (am_value << 1); }
  inline void set_d_am_by_c(uint8_t am_value) { d_am_by_c_ = (am_value << 1); }
  inline void set_phase_reset_flag(bool reset) { phase_reset_flag_ = reset; }

  // Output i, 0..65535
  inline uint16_t dac_code(uint8_t index) const { return dac_code_[index]; }

private:
  uint16_t shape_;
  int16_t shape_spread_;
  int32_t spread_;
  int16_t coupling_;
  int32_t attenuation_;
  int32_t offset_;
  PolyLfoFreqMultipliers freq_div_b_;
  PolyLfoFreqMultipliers freq_div_c_;
  PolyLfoFreqMultipliers freq_div_d_;
  uint8_t b_xor_a_;
  uint8_t c_xor_a_;
  uint8_t d_xor_a_;
  uint8_t b_am_by_a_;
  uint8_t c_am_by_b_;
  uint8_t d_am_by_c_;
  bool phase_reset_flag_;
  int16_t value_[kPolyLfoChannels];
  int16_t wt_value_[kPolyLfoChannels];
  uint32_t phase_[kPolyLfoChannels];
  uint16_t dac_code_[kPolyLfoChannels];
  uint32_t phase_difference_;
  uint32_t last_phase_difference_;
};

} // namespace modgen
