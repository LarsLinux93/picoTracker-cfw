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
#include "midifx/generators.h"
#include "midifx/notes.h"

namespace midifx {

using namespace modgen;

namespace {

const char *const kOffOn[] = {"Off", "On"};

#define GEN_COMMON                                                            \
  {"Ch", 1, 16, 1, nullptr}, {"Step", 0, kNumDivisions - 1, 12, kDivisionLabels}, \
      {"Gate %", 5, 100, 50, nullptr}, {"Velo", 1, 127, 100, nullptr},        \
      {"Thru", 0, 1, 0, kOffOn }

uint8_t foldNote(int v) {
  while (v < 0) v += 12;
  while (v > 127) v -= 12;
  return (uint8_t)v;
}

} // namespace

// --- NoteGenerator -----------------------------------------------------------

void NoteGenerator::process(const Msg &m, Sink &out) {
  if (m.isNoteOn()) input(m.data1);
  if (values_[THRU]) out.emit(m);
}

void NoteGenerator::play(Sink &out, uint8_t ch, uint8_t note, uint8_t vel) {
  uint16_t ticks = (uint16_t)(kTicksPerStep[values_[STEP]] * values_[GATE] / 100);
  if (ticks < 1) ticks = 1;
  Sounding *free = nullptr;
  for (Sounding &s : sounding_) {
    if (s.ticks && s.channel == ch && s.note == note) {
      out.emit(Msg::noteOff(ch, note)); // retrigger
      s.ticks = 0;
    }
    if (!s.ticks && !free) free = &s;
  }
  if (!free) { // all busy: release the one closest to its end
    free = &sounding_[0];
    for (Sounding &s : sounding_) {
      if (s.ticks < free->ticks) free = &s;
    }
    out.emit(Msg::noteOff(free->channel, free->note));
  }
  *free = {ch, note, ticks};
  out.emit(Msg::noteOn(ch, note, vel));
}

void NoteGenerator::tick(Sink &out) {
  for (Sounding &s : sounding_) {
    if (s.ticks && --s.ticks == 0) out.emit(Msg::noteOff(s.channel, s.note));
  }
  if (tick_ % kTicksPerStep[values_[STEP]] == 0) {
    tick_ = 0;
    step(out);
  }
  tick_++;
}

void NoteGenerator::start(Sink &out) {
  releaseAll(out);
  tick_ = 0;
  restart();
}

void NoteGenerator::reset(Sink &out) { releaseAll(out); }

void NoteGenerator::releaseAll(Sink &out) {
  for (Sounding &s : sounding_) {
    if (s.ticks) out.emit(Msg::noteOff(s.channel, s.note));
    s.ticks = 0;
  }
}

uint8_t NoteGenerator::pitch(uint32_t v, uint32_t max, int16_t low,
                             int16_t range, uint8_t root, uint8_t scale) {
  int n = low + (int)((v * (uint32_t)range + max / 2) / (max ? max : 1));
  return Constraint(foldNote(n), root, scale);
}

// --- Turing ------------------------------------------------------------------

namespace {
const char *const kRhythms[] = {"Every", "Bit 1", "Bit 1+2"};
const ParamInfo kTuringParams[] = {
    GEN_COMMON,
    {"Root", 0, 11, 0, kRootNames},
    {"Scale", 0, kNumScales - 1, 10, kScaleNames},
    {"Low", 0, 127, 48, nullptr},
    {"Range", 1, 48, 24, nullptr},
    {"Length", 3, 32, 16, nullptr},
    {"Chance", 0, 127, 16, nullptr},
    {"Rhythm", 0, 2, 0, kRhythms},
};
} // namespace

TuringGen::TuringGen() {
  setParams(kTuringParams, sizeof(kTuringParams) / sizeof(kTuringParams[0]));
  changed(LENGTH);
  changed(CHANCE);
}

void TuringGen::changed(uint8_t i) {
  if (i == LENGTH) turing_.set_length((uint8_t)values_[LENGTH]);
  // Chance 0..127: 0 = locked loop, 127 = flip every time
  if (i == CHANCE) {
    turing_.set_probability(values_[CHANCE] >= 127 ? 255
                                                   : (uint8_t)(values_[CHANCE] * 2));
  }
}

void TuringGen::step(Sink &out) {
  uint32_t r = turing_.Clock();
  bool play_it = values_[RHYTHM] == 0 || (values_[RHYTHM] == 1 && (r & 1)) ||
                 (values_[RHYTHM] == 2 && (r & 3));
  if (!play_it) return;
  uint32_t v = r & 0xFF;
  play(out, channel(),
       pitch(v, 255, values_[LOW], values_[RANGE], (uint8_t)values_[ROOT],
             (uint8_t)values_[SCALE]),
       velocity());
}

// --- Euclid ------------------------------------------------------------------

namespace {
const ParamInfo kEuclidParams[] = {
    GEN_COMMON,
    {"Steps", 1, 32, 16, nullptr},
    {"Beats", 0, 32, 4, nullptr},
    {"Rotate", 0, 31, 0, nullptr},
    {"Note", 0, 127, 36, nullptr},
    {"Accent", 0, 127, 0, nullptr},
};
} // namespace

EuclidGen::EuclidGen() {
  setParams(kEuclidParams, sizeof(kEuclidParams) / sizeof(kEuclidParams[0]));
}

void EuclidGen::step(Sink &out) {
  uint8_t steps = (uint8_t)values_[STEPS];
  if (pos_ >= steps) pos_ = 0;
  uint32_t p = EuclideanPattern(steps, (uint8_t)values_[BEATS],
                                (uint8_t)values_[ROTATE]);
  if (EuclideanStep(p, pos_)) {
    // Accent: louder on the first onset of the cycle
    uint8_t first = (uint8_t)__builtin_ctz(p | (1u << 31));
    int vel = velocity() + (pos_ == first ? values_[ACCENT] : 0);
    play(out, channel(), (uint8_t)values_[NOTE], (uint8_t)(vel > 127 ? 127 : vel));
  }
  pos_++;
}

// --- ASR ---------------------------------------------------------------------

namespace {
const char *const kAsrSources[] = {"Input", "Turing"};
const char *const kSpacings[] = {"Index", "Adjacent"};
const char *const kAsrNext[] = {"Ch+1", "Chord"};
const ParamInfo kAsrParams[] = {
    GEN_COMMON,
    {"Root", 0, 11, 0, kRootNames},
    {"Scale", 0, kNumScales - 1, 0, kScaleNames},
    {"Source", 0, 1, AsrGen::SOURCE_INPUT, kAsrSources},
    {"Index", 0, ShiftRegister::kMaxIndex, 3, nullptr},
    {"Spacing", 0, 1, 0, kSpacings},
    {"Freeze", 0, 1, 0, kOffOn},
    {"Hold", 4, ShiftRegister::kMaxIndex, 8, nullptr},
    {"Transp", -24, 24, 0, nullptr},
    {"Outs", 1, 4, 4, nullptr},
    {"Next", 0, 1, 0, kAsrNext},
};
} // namespace

AsrGen::AsrGen() {
  setParams(kAsrParams, sizeof(kAsrParams) / sizeof(kAsrParams[0]));
  turing_.set_length(16);
  turing_.set_probability(64);
}

void AsrGen::restart() { asr_.Init(); }

void AsrGen::step(Sink &out) {
  int16_t sample = last_;
  if (values_[SOURCE] == SOURCE_TURING) {
    sample = (int16_t)(48 + ((turing_.Clock() & 0xFF) * 24 + 127) / 255);
  }
  asr_.Clock(sample, (uint8_t)values_[INDEX], values_[FREEZE] != 0,
             (uint8_t)values_[HOLD], values_[SPACING] != 0);
  for (uint8_t i = 0; i < values_[OUTS]; i++) {
    int16_t n = asr_.tap(i);
    if (n < 0) continue;
    uint8_t note = Constraint(foldNote(n + values_[TRANSPOSE]),
                              (uint8_t)values_[ROOT], (uint8_t)values_[SCALE]);
    uint8_t ch = values_[NEXT] == 0 ? (uint8_t)((channel() + i) & 0x0F) : channel();
    play(out, ch, note, velocity());
  }
}

// --- Triads ------------------------------------------------------------------

namespace {
const char *const kModes[] = {"Major", "Minor"};
const char *const kTransforms[] = {"-", "P", "L", "R", "N", "S", "H", "Random"};
const ParamInfo kTriadParams[] = {
    GEN_COMMON,
    {"Root", 0, 127, 48, nullptr},
    {"Start", 0, 1, 0, kModes},
    {"T1", 0, 7, TRANSFORM_NONE, kTransforms},
    {"T2", 0, 7, TRANSFORM_P, kTransforms},
    {"T3", 0, 7, TRANSFORM_L, kTransforms},
    {"T4", 0, 7, TRANSFORM_R, kTransforms},
    {"Invert", -3, 3, 0, nullptr},
    {"Follow", 0, 1, 0, kOffOn},
    {"Bass", 0, 1, 0, kOffOn},
};
} // namespace

TriadGen::TriadGen() {
  setParams(kTriadParams, sizeof(kTriadParams) / sizeof(kTriadParams[0]));
  restart();
}

void TriadGen::restart() {
  state_.reset(values_[START] ? MODE_MINOR : MODE_MAJOR);
  slot_ = 0;
}

void TriadGen::input(uint8_t note) {
  if (values_[FOLLOW]) followed_ = note;
}

void TriadGen::step(Sink &out) {
  int t = values_[T1 + slot_];
  slot_ = (uint8_t)((slot_ + 1) & 3);
  if (t == 7) { // random P, L or R
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    t = TRANSFORM_P + (int)(rng_ % 3);
  }
  state_.apply((TransformType)t);
  int root = followed_ >= 0 && values_[FOLLOW] ? followed_ : values_[ROOT];
  state_.render(root, values_[INVERSION]);
  // Voice leading lets the triad wander; keep it within two octaves of the
  // root by folding.
  for (size_t i = values_[BASS] ? 0 : 1; i < 4; i++) {
    int n = state_.output(i);
    while (n < root - 12) n += 12;
    while (n > root + 24) n -= 12;
    play(out, channel(), foldNote(n), velocity());
  }
}

// --- Bytebeat ----------------------------------------------------------------

namespace {
const char *const kStrides[] = {"1",   "2",   "4",   "8",    "16",   "32",  "64",
                                "128", "256", "512", "1024", "2048", "4096"};
const char *const kLoops[] = {"Off", "4", "8", "16", "32", "64"};
const uint16_t kLoopSteps[] = {0, 4, 8, 16, 32, 64};
const ParamInfo kByteBeatParams[] = {
    GEN_COMMON,
    {"Root", 0, 11, 0, kRootNames},
    {"Scale", 0, kNumScales - 1, 11, kScaleNames},
    {"Low", 0, 127, 48, nullptr},
    {"Range", 1, 48, 24, nullptr},
    {"Equation", 0, ByteBeat::kNumEquations - 1, 0, kByteBeatNames},
    {"P0", 0, 127, 63, nullptr},
    {"P1", 0, 127, 63, nullptr},
    {"P2", 0, 127, 63, nullptr},
    {"Stride", 0, 12, 8, kStrides},
    {"Loop", 0, 5, 3, kLoops},
    {"Rest", 0, 127, 0, nullptr},
};
} // namespace

ByteBeatGen::ByteBeatGen() {
  setParams(kByteBeatParams,
            sizeof(kByteBeatParams) / sizeof(kByteBeatParams[0]));
  for (uint8_t i = kNumCommon; i < numParams(); i++) changed(i);
}

void ByteBeatGen::changed(uint8_t i) {
  int16_t v = values_[i];
  switch (i) {
  case EQUATION: bb_.set_equation((uint8_t)v); break;
  case P0: bb_.set_p0((uint8_t)(v * 2 + 1)); break;
  case P1: bb_.set_p1((uint8_t)(v * 2 + 1)); break;
  case P2: bb_.set_p2((uint8_t)(v * 2 + 1)); break;
  case STRIDE: bb_.set_stride(1u << v); break;
  case LOOP: bb_.set_loop(kLoopSteps[v]); break;
  default: break;
  }
}

void ByteBeatGen::step(Sink &out) {
  uint8_t s = bb_.Step();
  // Rest: samples below the threshold (0..255) play nothing
  if (s < values_[REST] * 2) return;
  play(out, channel(),
       pitch(s, 255, values_[LOW], values_[RANGE], (uint8_t)values_[ROOT],
             (uint8_t)values_[SCALE]),
       velocity());
}

} // namespace midifx
