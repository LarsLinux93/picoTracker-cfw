// Copyright 2013 Olivier Gillet, 2015, 2016 Patrick Dowling and Tim Churches
//
// From Ornament & Crime (https://github.com/mxmxmx/O_C), which carries
// Mutable Instruments code by Olivier (now Emilie) Gillet.
// Ported to the picoTracker SEQTRAK firmware, 2026.
// From O_C frames_poly_lfo.cpp: see poly_lfo.h.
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
// Poly LFO.
#include "modgen/poly_lfo.h"
#include "modgen/dsp.h"
#include "modgen/resources.h"

namespace modgen {

const int32_t PolyLfoFreqMultNumerators[POLYLFO_FREQ_MULT_LAST] = {
    268435456, 251658240, 234881024, 218103808, 201326592, 184549376,
    167772160, 150994944, 134217728, 117440512, 100663296, 83886080,
    67108864,  50331648,  41943040,  33554432,  27962027,  25165824,
    20971520,  16777216,  13421772,  11184810,  10066329,  8388608,
    6710886,   5592405,   4194304,   3355443,   2796202,   2396745,
    2097152,   1864135,   1677721,   1525201,   1398101,   1290555,
    1198372,   1118481,   1048576,
};

const char *const kPolyLfoFreqMultLabels[POLYLFO_FREQ_MULT_LAST] = {
    "x16",  "x15",  "x14",  "x13",  "x12",  "x11",  "x10",  "x9",
    "x8",   "x7",   "x6",   "x5",   "x4",   "x3",   "x5/2", "x2",
    "x5/3", "x3/2", "x5/4", "x1",   "x4/5", "x2/3", "x3/5", "x1/2",
    "x2/5", "x1/3", "x1/4", "x1/5", "x1/6", "x1/7", "x1/8", "x1/9",
    "x1/10", "x1/11", "x1/12", "x1/13", "x1/14", "x1/15", "x1/16",
};

void PolyLfo::Init() {
  spread_ = 0;
  shape_ = 0;
  shape_spread_ = 0;
  coupling_ = 0;
  attenuation_ = 58880;
  offset_ = 0;
  freq_div_b_ = freq_div_c_ = freq_div_d_ = POLYLFO_FREQ_MULT_NONE;
  b_xor_a_ = c_xor_a_ = d_xor_a_ = 0;
  b_am_by_a_ = 0;
  c_am_by_b_ = 0;
  d_am_by_c_ = 0;
  phase_reset_flag_ = false;
  for (size_t i = 0; i < kPolyLfoChannels; ++i) {
    value_[i] = 0;
    wt_value_[i] = 0;
    phase_[i] = 0;
    dac_code_[i] = 32768;
  }
  phase_difference_ = 0;
  last_phase_difference_ = 0;
}

void PolyLfo::Render(uint32_t phase_increment_ch1, bool reset_phase) {
  // reset phase
  if (reset_phase || phase_reset_flag_) {
    for (size_t i = 0; i < kPolyLfoChannels; ++i) {
      phase_[i] = 0;
    }
    phase_reset_flag_ = false;
  } else {
    phase_[0] += phase_increment_ch1;
    PolyLfoFreqMultipliers FreqDivs[] = {POLYLFO_FREQ_MULT_NONE, freq_div_b_,
                                         freq_div_c_, freq_div_d_};
    for (uint8_t i = 1; i < kPolyLfoChannels; ++i) {
      if (FreqDivs[i] == POLYLFO_FREQ_MULT_NONE) {
        phase_[i] += phase_increment_ch1;
      } else {
        phase_[i] += multiply_u32xu32_rshift24(
            phase_increment_ch1, PolyLfoFreqMultNumerators[FreqDivs[i]]);
      }
    }
    // Advance phasors.
    if (spread_ >= 0) {
      phase_difference_ = static_cast<uint32_t>(spread_) << 15;
      if (freq_div_b_ == POLYLFO_FREQ_MULT_NONE) {
        phase_[1] = phase_[0] + phase_difference_;
      } else {
        phase_[1] = phase_[1] - last_phase_difference_ + phase_difference_;
      }
      if (freq_div_c_ == POLYLFO_FREQ_MULT_NONE) {
        phase_[2] = phase_[0] + (2 * phase_difference_);
      } else {
        phase_[2] = phase_[2] - last_phase_difference_ + phase_difference_;
      }
      if (freq_div_d_ == POLYLFO_FREQ_MULT_NONE) {
        phase_[3] = phase_[0] + (3 * phase_difference_);
      } else {
        phase_[3] = phase_[3] - last_phase_difference_ + phase_difference_;
      }
    } else {
      for (uint8_t i = 1; i < kPolyLfoChannels; ++i) {
        phase_[i] -= i * (phase_increment_ch1 >> 16) * spread_;
      }
    }
    last_phase_difference_ = phase_difference_;
  }

  const uint8_t *sine = &wt_lfo_waveforms[17 * 257];
  uint16_t wavetable_index = shape_;
  uint8_t xor_depths[] = {0, b_xor_a_, c_xor_a_, d_xor_a_};
  uint8_t am_depths[] = {0, b_am_by_a_, c_am_by_b_, d_am_by_c_};
  // Wavetable lookup
  for (uint8_t i = 0; i < kPolyLfoChannels; ++i) {
    uint32_t phase = phase_[i];
    if (coupling_ > 0) {
      phase += value_[(i + 1) % kPolyLfoChannels] * coupling_;
    } else {
      phase += value_[(i + kPolyLfoChannels - 1) % kPolyLfoChannels] *
               -coupling_;
    }
    const uint8_t *a = &wt_lfo_waveforms[(wavetable_index >> 12) * 257];
    const uint8_t *b = a + 257;
    wt_value_[i] = Crossfade(a, b, phase, wavetable_index << 4);
    value_[i] = Interpolate824(sine, phase);
    // add bit-XOR
    uint8_t depth_xor = xor_depths[i];
    uint32_t code;
    if (depth_xor) {
      code = (uint16_t)(wt_value_[i] + 32768) ^
             ((((uint16_t)(wt_value_[0] + 32768)) >> depth_xor) << depth_xor);
    } else {
      code = (uint16_t)(wt_value_[i] + 32768);
    }
    // cross-channel AM (channel 0 has none)
    if (i > 0) {
      code = (code * (65535 - (((65535 - dac_code_[i - 1]) * am_depths[i]) >>
                               8))) >> 16;
    }
    // attenuation and offset
    int32_t out = (int32_t)((code * attenuation_) >> 16) + offset_;
    dac_code_[i] = (uint16_t)(out < 0 ? 0 : (out > 65535 ? 65535 : out));
    wavetable_index += shape_spread_;
  }
}

} // namespace modgen
