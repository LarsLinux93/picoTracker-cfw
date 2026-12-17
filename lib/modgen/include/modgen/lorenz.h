// Copyright 2014 Olivier Gillet.
// Copyright 2016 Tim Churches (O_C changes).
//
// From Ornament & Crime (https://github.com/mxmxmx/O_C), which carries
// Mutable Instruments code by Olivier (now Emilie) Gillet.
// Ported to the picoTracker SEQTRAK firmware, 2026.
// From O_C streams_lorenz_generator.h/.cpp. Changes: one Lorenz and one
// Rössler system instead of two of each; the six raw outputs are exposed and
// the sum/XOR output mixes are left to the caller; the rate is an 8-bit
// index; the Lorenz output scaling no longer overflows 32 bits.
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
// Lorenz and Rössler systems.
#pragma once
#include <stdint.h>

namespace modgen {

enum LorenzOutput {
  LORENZ_X, LORENZ_Y, LORENZ_Z, ROSSLER_X, ROSSLER_Y, ROSSLER_Z,
  LORENZ_OUTPUT_LAST
};
extern const char *const kLorenzOutputLabels[LORENZ_OUTPUT_LAST];

class LorenzGenerator {
public:
  LorenzGenerator() {
    set_rho(63 * 256 + 255);
    Init();
  }
  void Init();
  // One step. rate 0..255 picks the step size; range 0..5 multiplies the
  // Lorenz step by 2^range (the Rössler step is fixed by rate).
  void Process(uint8_t rate, uint8_t range);
  // Shape: rho for Lorenz, c for Rössler, 0..32767. O_C's "Rho/c" setting
  // 4..127 (default 63) gives (setting + 1) * 256 - 1.
  void set_rho(int16_t rho) {
    int64_t r = rho;
    rho_ = r * (1 << 13) + int64_t(24) * (1 << 24);
    c_ = (r + (6 << 3)) * (1 << 13);
  }
  // Output 0..65535
  uint16_t value(uint8_t output) const {
    return output < LORENZ_OUTPUT_LAST ? value_[output] : 0;
  }

private:
  int32_t Lx_, Ly_, Lz_;
  int32_t Rx_, Ry_, Rz_;
  int64_t rho_, c_;
  uint16_t value_[LORENZ_OUTPUT_LAST];
};

} // namespace modgen
