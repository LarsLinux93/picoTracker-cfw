// Copyright 2015, 2013 Tim Churches, Olivier Gillet
//
// From Ornament & Crime (https://github.com/mxmxmx/O_C), which carries
// Mutable Instruments code by Olivier (now Emilie) Gillet.
// Ported to the picoTracker SEQTRAK firmware, 2026.
// From O_C peaks_bytebeat.cpp: see bytebeat.h.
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
// Bytebeat equations.
#include "modgen/bytebeat.h"

namespace modgen {

const char *const kByteBeatNames[ByteBeat::kNumEquations] = {
    "hope", "love",  "life",  "age",   "clysm", "monk", "NERV", "Trurl",
    "Pirx", "Snaut", "Hari",  "Kris",  "Tichy", "Bregg", "Avon", "Orac"};

namespace {
// Division, modulo and right shift that are defined for every input
inline uint32_t D(uint32_t a, uint32_t b) { return b ? a / b : 0; }
inline uint32_t M(uint32_t a, uint32_t b) { return b ? a % b : 0; }
inline uint32_t SHR(uint32_t a, uint32_t n) { return n < 32 ? a >> n : 0; }
} // namespace

uint8_t ByteBeat::Step() {
  if (loop_ && steps_ >= loop_) {
    t_ = 0;
    steps_ = 0;
  }
  uint8_t s = Compute(t_);
  t_ += stride_;
  steps_++;
  return s;
}

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wparentheses"
uint8_t ByteBeat::Compute(uint32_t t) {
  const uint32_t pitch = pitch_;
  const uint32_t p0 = p0_, p1 = p1_, p2 = p2_;
  const uint32_t tp = t * pitch;
  const uint32_t last = last_sample_;
  uint32_t sample = 0;
  switch (equation_) {
  case 0: // hope
    sample = ((((tp * 3) & (t >> 10)) | ((tp * p0) & (t >> 10)) |
               ((t * 10) & ((t >> 8) * p1) & p2)) & 0xFF);
    break;
  case 1: // love
    sample = ((((tp * p0) & (t >> 4)) | ((t * p2) & (t >> 7)) |
               ((t * p1) & (t >> 10))) & 0xFF);
    break;
  case 2: // life
    sample = (((((SHR(tp, p0) | tp) | SHR(tp, p0)) * p2) & ((5 * tp) | SHR(tp, p2))) |
              (tp ^ M(t, p1))) & 0xFF;
    break;
  case 3: // age
    sample = (SHR(t, p2 >> 4)) &
             D(t << 3, (t * p1 * (t >> 11)) % (3 + ((t >> (16 - (p0 >> 4))) % 22)));
    break;
  case 4: // clysm
    sample = SHR(SHR((tp - ((tp & p0) * p1 - 1668899) * ((tp >> 15) % 15 * tp)),
                     (tp >> 12) % 16),
                 p2 % 15);
    break;
  case 5: // monk
    sample = ((M(tp, p0) >> 2) & p1) * SHR(t, p2 >> 5);
    break;
  case 6: // NERV
    sample = D((p0 - ((D(p2 + 1, tp) ^ p0) | (tp ^ (922 + p0)))) * (p2 + 1), p0) *
             SHR(tp + p1, p1 % 19);
    break;
  case 7: // Trurl
    sample = (tp / (40 + p0) * (tp + tp | 4 - (p1 + 20))) + (tp * (p2 >> 5));
    break;
  case 8: // Pirx
    sample = D(M(tp >> ((p0 >> 12) % 12), t >> ((p1 % 12) + 1)) -
                   SHR(t, (t >> (p2 % 10)) % 12),
               (t >> ((p0 >> 2) % 15)) % 15)
             << 4;
    break;
  case 9: // Snaut
    sample = M(tp + last + D(p1, p0), p0 | (tp + p2));
    break;
  case 10: // Hari
    sample = ((0 & (251 & (tp / (100 + p0)))) |
              ((D(last, tp) | (tp / (100 * (p1 + 1)))) * (tp | p2)));
    break;
  case 11: // Kris
    sample = ((tp >> 3) * ((p0 - 643) | ((M(325, t) | p1) & t)) -
              M(D((t >> 6) * 35, p2), t)) >> 6;
    break;
  case 12: // Tichy
    sample = (tp >> 7 & t >> 7) | t >> 8;
    break;
  case 13: // Bregg
    sample = (tp & (p0 + 2)) - D(D(D(t, p1), last), p2);
    break;
  case 14: // Avon
    sample = ((p0 ^ SHR(tp, p1 >> 3)) - SHR(t, p2 >> 2) - M(t, t & p1));
    break;
  case 15: // Orac
    sample = ((p0 + tp) >> (p1 % 12)) |
             (((M(last, (p0 + tp) >> (p0 % 4)) + 11 + p2) ^ t) >> (p2 >> 12));
    break;
  }
  last_sample_ = (uint16_t)sample;
  return (uint8_t)sample;
}
#pragma GCC diagnostic pop

} // namespace modgen
