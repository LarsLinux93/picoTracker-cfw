// Copyright 2026 the picoTracker SEQTRAK firmware authors.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <http://www.gnu.org/licenses/>.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#include "midifx/effect.h"
#include <stdio.h>

namespace midifx {

// From midipal app.cc (midi_clock_tick_per_step) and resources/strings.py.
const uint8_t kTicksPerStep[kNumDivisions] = {
    192, 144, 96, 72, 64, 48, 36, 32, 24, 16, 12, 8, 6, 4, 3, 2, 1};
const char *const kDivisionLabels[kNumDivisions] = {
    "2/1", "3/2", "1/1", "3/4", "2/3", "1/2", "3/8", "1/3", "1/4",
    "1/6", "1/8", "1/12", "1/16", "1/24", "1/32", "1/48", "1/96"};

void Effect::setParams(const ParamInfo *params, uint8_t count) {
  params_ = params;
  numParams_ = count > kMaxParams ? kMaxParams : count;
  for (uint8_t i = 0; i < numParams_; i++) {
    values_[i] = params_[i].initial;
  }
}

void Effect::set(uint8_t i, int16_t value) {
  if (i >= numParams_) {
    return;
  }
  const ParamInfo &p = params_[i];
  if (value < p.min) {
    value = p.min;
  }
  if (value > p.max) {
    value = p.max;
  }
  values_[i] = value;
  changed(i);
}

void Effect::format(uint8_t i, char *out, uint8_t size) const {
  if (i >= numParams_) {
    out[0] = 0;
    return;
  }
  const ParamInfo &p = params_[i];
  if (p.labels) {
    snprintf(out, size, "%s", p.labels[values_[i] - p.min]);
  } else if (p.min < 0 && values_[i] > 0) {
    snprintf(out, size, "+%d", values_[i]);
  } else {
    snprintf(out, size, "%d", values_[i]);
  }
}

} // namespace midifx
