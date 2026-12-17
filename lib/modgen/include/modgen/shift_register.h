// Copyright (c) 2014-2017 Max Stadler, Patrick Dowling
//
// From Ornament & Crime (https://github.com/mxmxmx/O_C).
// Ported to the picoTracker SEQTRAK firmware, 2026.
// From O_C util/util_ringbuffer.h and APP_ASR.ino (the "CopierMaschine"
// analog shift register): the ring buffer, freeze and the four indexed taps.
// Changes: notes are int16_t; the CV inputs, quantiser and menus are left to
// the caller.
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
// Analog shift register: each clock pushes a value; four taps read it back
// `index` steps apart, so a melody is copied to the next voice later. While
// frozen, the taps cycle through the last `hold` values instead.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace modgen {

class ShiftRegister {
public:
  static const size_t kSize = 256; // power of two
  static const uint8_t kTaps = 4;
  static const uint8_t kMaxIndex = kSize / kTaps - 1;

  ShiftRegister() { Init(); }
  void Init(int16_t fill = -1) {
    write_ptr_ = poke_ptr_ = 0;
    for (auto &v : buffer_) v = fill;
  }

  // One clock. `index` 0..63: tap 1 reads `index` steps back and each
  // further tap index + 1 steps further (O_C's default), or, with
  // `adjacent`, one step further (O_C's other "delay mechanics"). `hold` 4..63 is the loop length while frozen.
  void Clock(int16_t sample, uint8_t index, bool freeze, uint8_t hold,
             bool adjacent = false) {
    if (index > kMaxIndex) index = kMaxIndex;
    if (freeze) {
      size_t start = write_ptr_ - hold;
      poke_ptr_ = (poke_ptr_ >= write_ptr_) ? start : poke_ptr_;
      poke_ptr_++;
    } else {
      buffer_[write_ptr_ & (kSize - 1)] = sample;
      poke_ptr_ = ++write_ptr_;
    }
    size_t delay = adjacent ? 0 : index;
    size_t offset = index;
    for (uint8_t i = 0; i < kTaps; i++) {
      taps_[i] = Poke(offset++);
      offset += delay;
    }
  }

  int16_t tap(uint8_t i) const { return i < kTaps ? taps_[i] : -1; }

private:
  int16_t Poke(size_t index_offset) const {
    return buffer_[((poke_ptr_ - 1) - index_offset) & (kSize - 1)];
  }

  int16_t buffer_[kSize];
  size_t write_ptr_, poke_ptr_;
  int16_t taps_[kTaps] = {-1, -1, -1, -1};
};

} // namespace modgen
