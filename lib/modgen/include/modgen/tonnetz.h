// Copyright (c) 2015, 2016 Patrick Dowling
//
// From Ornament & Crime (https://github.com/mxmxmx/O_C).
// Ported to the picoTracker SEQTRAK firmware, 2026.
// From O_C tonnetz/tonnetz.h, tonnetz_abstract_triad.h and tonnetz_state.h
// (the "Harrington 1200" app), merged into one file. Changes: namespace
// modgen; the transform history is dropped.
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
// Neo-Riemannian transformations on triads: P (parallel), L (leading-tone
// exchange), R (relative) and the compound N (RLP), S (LPR) and H (LPL).
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace modgen {

enum TriadMode { MODE_MAJOR, MODE_MINOR, MODE_LAST };

enum TransformType {
  TRANSFORM_NONE, TRANSFORM_P, TRANSFORM_L, TRANSFORM_R,
  TRANSFORM_N, TRANSFORM_S, TRANSFORM_H, TRANSFORM_LAST
};

// A triad stored as intervals; the root index is needed for transforms.
class AbstractTriad {
public:
  static const size_t NOTES = 3;

  AbstractTriad() { init(MODE_MAJOR); }
  void init(TriadMode mode) {
    static const int intervals[MODE_LAST][NOTES] = {{0, 4, 7}, {0, 3, 7}};
    mode_ = mode;
    for (size_t n = 0; n < NOTES; ++n) notes_[n] = intervals[mode_][n];
    root_index_ = 0;
  }
  TriadMode mode() const { return mode_; }
  void apply_offsets(const int *offsets) {
    for (size_t n = 0; n < NOTES; ++n) {
      notes_[(root_index_ + n) % NOTES] += offsets[n];
    }
  }
  void change_mode() { mode_ = static_cast<TriadMode>(MODE_MINOR - mode_); }
  void shift_root(size_t offset) {
    root_index_ = (root_index_ + offset) % NOTES;
  }
  // The three notes above `root`, in the given inversion (-3..3 and more).
  void render(int root, int inversion, int *dest) const {
    int offsets[NOTES] = {0, 0, 0};
    size_t base = calc_inversion_offsets(inversion, offsets);
    for (size_t n = 0; n < NOTES; ++n) {
      const size_t index = (base + n) % NOTES;
      dest[n] = root + notes_[index] + offsets[index];
    }
  }

private:
  size_t calc_inversion_offsets(int inversion, int *offsets) const {
    size_t base = root_index_;
    if (inversion > 0) {
      offsets[base] += ((inversion + 2) / 3) * 12;
      offsets[(base + 1) % 3] += ((inversion + 1) / 3) * 12;
      offsets[(base + 2) % 3] += ((inversion + 0) / 3) * 12;
      base = (base + inversion) % NOTES;
    } else if (inversion < 0) {
      inversion = -inversion;
      offsets[(base + 2) % 3] -= ((inversion + 2) / 3) * 12;
      offsets[(base + 1) % 3] -= ((inversion + 1) / 3) * 12;
      offsets[base] -= ((inversion + 0) / 3) * 12;
      base = (base + 2 * inversion) % NOTES;
    }
    return base;
  }

  size_t root_index_;
  TriadMode mode_;
  int notes_[NOTES];
};

inline AbstractTriad apply_transformation(TransformType type,
                                          const AbstractTriad &source) {
  struct Transformation {
    size_t root_shift; // +1 = root -> third, +2 = root -> fifth
    int offsets[AbstractTriad::NOTES];
  };
  static const Transformation table[TRANSFORM_LAST][2] = {
      {{0, {0, 0, 0}}, {0, {0, 0, 0}}},     // NONE
      {{0, {0, -1, 0}}, {0, {0, 1, 0}}},    // P
      {{1, {-1, 0, 0}}, {2, {0, 0, 1}}},    // L
      {{2, {0, 0, 2}}, {1, {-2, 0, 0}}},    // R
      {{1, {0, 1, 1}}, {2, {-1, -1, 0}}},   // N
      {{0, {1, 0, 1}}, {0, {-1, 0, -1}}},   // S
      {{2, {-1, -1, 1}}, {1, {-1, 1, 1}}},  // H
  };
  if (type == TRANSFORM_NONE || type >= TRANSFORM_LAST) return source;
  const Transformation &t = table[type][source.mode()];
  AbstractTriad result = source;
  result.change_mode();
  result.apply_offsets(t.offsets);
  result.shift_root(t.root_shift);
  return result;
}

class TonnetzState {
public:
  TonnetzState() { reset(MODE_MAJOR); }
  void reset(TriadMode mode) { chord_.init(mode); }
  void apply(TransformType t) { chord_ = apply_transformation(t, chord_); }
  // outputs: [0] = root, [1..3] = the triad's notes
  void render(int root, int inversion) {
    outputs_[0] = root;
    chord_.render(root, inversion, outputs_ + 1);
  }
  int output(size_t i) const { return outputs_[i]; }
  const AbstractTriad &chord() const { return chord_; }

private:
  AbstractTriad chord_;
  int outputs_[1 + AbstractTriad::NOTES] = {};
};

} // namespace modgen
