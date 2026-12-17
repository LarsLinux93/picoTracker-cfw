// Copyright 2014 Olivier Gillet.
// Copyright 2016 Tim Churches (O_C changes).
//
// From Ornament & Crime (https://github.com/mxmxmx/O_C), which carries
// Mutable Instruments code by Olivier (now Emilie) Gillet.
// Ported to the picoTracker SEQTRAK firmware, 2026.
// From O_C streams_lorenz_generator.cpp: see lorenz.h.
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
#include "modgen/lorenz.h"
#include "modgen/resources.h"

namespace modgen {

const char *const kLorenzOutputLabels[LORENZ_OUTPUT_LAST] = {
    "Lor X", "Lor Y", "Lor Z", "Ros X", "Ros Y", "Ros Z"};

namespace {
const int64_t sigma = 10.0 * (1 << 24);
const int64_t beta = 8.0 / 3.0 * (1 << 24);
const int64_t a = 0.1 * (1 << 24);
const int64_t b = 0.1 * (1 << 24);

uint16_t clamp16(int32_t v) {
  return v < 0 ? 0 : v > 65535 ? 65535 : static_cast<uint16_t>(v);
}
} // namespace

void LorenzGenerator::Init() {
  Lx_ = 0.1 * (1 << 24);
  Ly_ = 0;
  Lz_ = 0;
  Rx_ = 0.1 * (1 << 24);
  Ry_ = 0;
  Rz_ = 0;
  for (auto &v : value_) v = 32768;
}

void LorenzGenerator::Process(uint8_t rate, uint8_t range) {
  if (range > 5) range = 5;
  // Lorenz
  int64_t Ldt = static_cast<int64_t>(lut_lorenz_rate[rate] >> (5 - range));
  int32_t Lx = Lx_ + (Ldt * ((sigma * (Ly_ - Lx_)) >> 24) >> 24);
  int32_t Ly = Ly_ + (Ldt * ((Lx_ * (rho_ - Lz_) >> 24) - Ly_) >> 24);
  int32_t Lz =
      Lz_ + (Ldt * ((Lx_ * int64_t(Ly_) >> 24) - (beta * Lz_ >> 24)) >> 24);
  Lx_ = Lx;
  Ly_ = Ly;
  Lz_ = Lz;
  value_[LORENZ_X] = clamp16(int32_t((int64_t(Lx) * 3) >> 16) + 32769);
  value_[LORENZ_Y] = clamp16(int32_t((int64_t(Ly) * 3) >> 16) + 32769);
  value_[LORENZ_Z] = clamp16(int32_t((int64_t(Lz) * 3) >> 16));

  // Rössler
  int64_t Rdt = static_cast<int64_t>(lut_lorenz_rate[rate]);
  int32_t Rx = Rx_ + ((Rdt * (-Ry_ - Rz_)) >> 24);
  int32_t Ry = Ry_ + ((Rdt * (Rx_ + ((a * Ry_) >> 24))) >> 24);
  int32_t Rz = Rz_ + ((Rdt * (b + ((Rz_ * (Rx_ - c_)) >> 24))) >> 24);
  Rx_ = Rx;
  Ry_ = Ry;
  Rz_ = Rz;
  value_[ROSSLER_X] = clamp16((Rx >> 14) + 32769);
  value_[ROSSLER_Y] = clamp16((Ry >> 14) + 32769);
  value_[ROSSLER_Z] = clamp16(Rz >> 14);
}

} // namespace modgen
