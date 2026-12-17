// Copyright 2026 the picoTracker SEQTRAK firmware authors.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Euclidean rhythms: `beats` onsets spread as evenly as possible over
// `steps` steps (Bjorklund's algorithm, as used by O_C's tables), then
// rotated. Computed with Bresenham's line instead of a table; the result has
// the same onsets as Bjorklund up to rotation, and step 0 is always an
// onset when rotation is 0 and beats > 0.
#pragma once
#include <stdint.h>

namespace modgen {

// Bit i set = onset at step i. steps 1..32; beats are clamped to steps.
inline uint32_t EuclideanPattern(uint8_t steps, uint8_t beats,
                                 uint8_t rotation) {
  if (steps == 0) return 0;
  if (steps > 32) steps = 32;
  if (beats > steps) beats = steps;
  uint32_t pattern = 0;
  for (uint8_t i = 0; i < steps; i++) {
    // onset where floor(i * beats / steps) increases
    uint32_t a = (uint32_t)i * beats;
    if (beats && (a % steps) < beats) pattern |= 1u << i;
  }
  rotation %= steps;
  if (rotation) {
    uint32_t mask = steps == 32 ? 0xffffffffu : (1u << steps) - 1;
    pattern = ((pattern << rotation) | (pattern >> (steps - rotation))) & mask;
  }
  return pattern;
}

inline bool EuclideanStep(uint32_t pattern, uint8_t step) {
  return step < 32 && ((pattern >> step) & 1u);
}

} // namespace modgen
