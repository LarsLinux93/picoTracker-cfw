// Copyright 2013 Olivier Gillet (Mutable Instruments Frames, Peaks, Streams).
// Copyright 2015, 2016 Patrick Dowling, Tim Churches (Ornament & Crime).
// Lookup tables from O_C software/o_c_REV/frames_resources.cpp,
// peaks_resources.cpp and streams_resources.cpp
// (https://github.com/mxmxmx/O_C), copied unchanged for the picoTracker
// SEQTRAK firmware, 2026.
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

#pragma once
#include <stdint.h>

namespace modgen {

static const uint8_t kNumEnvShapes = 11;

extern const uint8_t wt_lfo_waveforms[18 * 257];
extern const uint16_t lut_gravity[257];
extern const uint32_t lut_lorenz_rate[257];
extern const uint16_t *const lut_env_shapes[kNumEnvShapes];

} // namespace modgen
