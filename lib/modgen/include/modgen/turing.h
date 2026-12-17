// Copyright (c) 2016 Patrick Dowling
//
// From Ornament & Crime (https://github.com/mxmxmx/O_C).
// Ported to the picoTracker SEQTRAK firmware, 2026.
// From O_C util/util_turing.h. Changes: random numbers come from a small
// xorshift generator with a seed, so tests are repeatable; probability
// 0..255 is the chance to flip a bit (0 = locked loop, 255 = always flip, as
// in O_C).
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
// Turing machine: a shift register that loops its bits and flips one with a
// given probability on each clock, so a pattern repeats with variations.
#pragma once
#include <stdint.h>

namespace modgen {

class TuringShiftRegister {
public:
  static const uint8_t kMinLength = 3;
  static const uint8_t kMaxLength = 32;

  TuringShiftRegister() { Init(); }
  void Init(uint32_t seed = 0x1234567u) {
    length_ = 16;
    probability_ = 128;
    shift_register_ = 0xffffffff;
    rng_ = seed ? seed : 1;
  }

  // One step; returns the register's `length` low bits.
  uint32_t Clock() {
    uint32_t shift_register = shift_register_;
    if (probability_ == 255 || random(255) < probability_) {
      shift_register ^= 0x1;
    }
    uint32_t lsb_mask = 0x1u << (length_ - 1);
    if (shift_register & 0x1) {
      shift_register = (shift_register >> 1) | lsb_mask;
    } else {
      shift_register = (shift_register >> 1) & ~lsb_mask;
    }
    if (!shift_register) {  // never all zero
      shift_register |= (random(2) << (length_ - 1));
    }
    shift_register_ = shift_register;
    return value();
  }

  uint32_t value() const {
    return length_ >= 32 ? shift_register_
                         : shift_register_ & ~(0xffffffffu << length_);
  }

  void set_length(uint8_t length) {
    if (length < kMinLength) length = kMinLength;
    if (length > kMaxLength) length = kMaxLength;
    if (length > length_ && length_ < 32) {
      shift_register_ |= (random(2) << length_);
    }
    length_ = length;
  }
  uint8_t length() const { return length_; }
  void set_probability(uint8_t p) { probability_ = p; }
  uint32_t get_shift_register() const { return shift_register_; }

private:
  uint32_t random(uint32_t below) {
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    return rng_ % below;
  }

  uint8_t length_;
  uint8_t probability_;
  uint32_t shift_register_;
  uint32_t rng_;
};

} // namespace modgen
