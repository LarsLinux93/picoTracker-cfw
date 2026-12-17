// Copyright 2015, 2013 Tim Churches, Olivier Gillet
//
// From Ornament & Crime (https://github.com/mxmxmx/O_C), which carries
// Mutable Instruments code by Olivier (now Emilie) Gillet.
// Ported to the picoTracker SEQTRAK firmware, 2026.
// From O_C peaks_bytebeat.h/.cpp. Changes: only the stepped mode is kept
// (each Step() advances t by the stride), loops are counted in steps; every
// division and modulo by a value that can be 0 returns 0 instead of
// trapping, and shifts by 32 or more give 0 as on ARM, so the equations are
// defined on any CPU.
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
// Bytebeat: 16 one-line equations of a counter t that make 8-bit patterns.
#pragma once
#include <stdint.h>

namespace modgen {

class ByteBeat {
public:
  static const uint8_t kNumEquations = 16;

  ByteBeat() { Init(); }
  void Init() {
    equation_ = 0;
    pitch_ = 1;
    p0_ = p1_ = p2_ = 127;
    t_ = 0;
    stride_ = 1;
    loop_ = 0;
    steps_ = 0;
    last_sample_ = 13;
  }
  // Back to t = 0.
  void Reset() {
    t_ = 0;
    steps_ = 0;
  }
  // Advance t by the stride (back to 0 after `loop` steps when loop > 0)
  // and return the next sample, 0..255.
  uint8_t Step();
  // The sample for t without advancing.
  uint8_t Compute(uint32_t t);

  void set_equation(uint8_t e) { equation_ = e % kNumEquations; }
  void set_pitch(uint8_t p) { pitch_ = p ? p : 1; }
  void set_p0(uint8_t p) { p0_ = p; }
  void set_p1(uint8_t p) { p1_ = p; }
  void set_p2(uint8_t p) { p2_ = p; }
  void set_stride(uint32_t s) { stride_ = s ? s : 1; }
  void set_loop(uint16_t steps) { loop_ = steps; }
  uint32_t t() const { return t_; }

private:
  uint8_t equation_;
  uint8_t pitch_;
  uint8_t p0_, p1_, p2_;
  uint16_t last_sample_;
  uint32_t t_;
  uint32_t stride_;
  uint16_t loop_;
  uint16_t steps_;
};

extern const char *const kByteBeatNames[ByteBeat::kNumEquations];

} // namespace modgen
