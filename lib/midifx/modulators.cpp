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
#include "midifx/modulators.h"

namespace midifx {

using namespace modgen;

const uint16_t kLengthTicks[kNumLengths] = {0,  1,  2,   3,   6,   12,  24,
                                            48, 96, 192, 384, 768, 1536};
const char *const kLengthLabels[kNumLengths] = {
    "0",     "1 tick", "2 tick", "1/32",  "1/16",  "1/8",  "1/4",
    "1/2",   "1 bar",  "2 bars", "4 bars", "8 bars", "16 bar"};

namespace {

const char *const kNextLabels[] = {"Ch+1", "CC+1"};
const char *const kOffOn[] = {"Off", "Note"};

#define COMMON_PARAMS(cc)                                                     \
  {"CC", 0, 127, cc, nullptr}, {"Ch", 1, 16, 1, nullptr},                     \
      {"Min", 0, 127, 0, nullptr}, {"Max", 0, 127, 127, nullptr},             \
      {"Outs", 1, 4, 1, nullptr}, {"Next", 0, 1, 0, kNextLabels }

// 0..127 to 0..65535
uint16_t wide(int16_t v) { return (uint16_t)((int32_t)v * 65535 / 127); }
// -64..63 to 0..65535, 0 in the middle
uint16_t centred(int16_t v) {
  int32_t x = 32768 + v * 512;
  return (uint16_t)(x < 0 ? 0 : x > 65535 ? 65535 : x);
}

} // namespace

// --- Modulator --------------------------------------------------------------

void Modulator::process(const Msg &m, Sink &out) {
  if (m.isNoteOn()) {
    if (held_ == 0) pending_ |= CONTROL_GATE_RISING;
    if (held_ < 255) held_++;
  } else if (m.isNoteOff()) {
    if (held_ > 0 && --held_ == 0) pending_ |= CONTROL_GATE_FALLING;
  }
  out.emit(m);
}

void Modulator::tick(Sink &out) {
  uint8_t gate = pending_ | (held_ ? CONTROL_GATE : 0);
  // A note shorter than a tick still opens the gate for one tick.
  if (gate & CONTROL_GATE_RISING) gate |= CONTROL_GATE;
  pending_ = 0;
  step(gate);
  send(out);
}

void Modulator::send(Sink &out) {
  int16_t lo = values_[MIN], hi = values_[MAX];
  uint8_t n = outputs();
  for (uint8_t i = 0; i < n && i < kMaxOutputs; i++) {
    int32_t v = lo + (((int32_t)(hi - lo) * output(i)) + (hi > lo ? 32767 : -32767)) / 65535;
    uint8_t value = (uint8_t)(v < 0 ? 0 : v > 127 ? 127 : v);
    if (value == last_[i]) continue;
    last_[i] = value;
    uint8_t channel = (uint8_t)(values_[CHANNEL] - 1);
    uint8_t cc = (uint8_t)values_[CC];
    if (values_[NEXT] == 0) {
      channel = (uint8_t)((channel + i) & 0x0F);
    } else {
      cc = (uint8_t)((cc + i) & 0x7F);
    }
    out.emit({(uint8_t)(0xB0 | channel), cc, value});
  }
}

void Modulator::start(Sink &out) {
  (void)out;
  for (auto &l : last_) l = 0xFF;
  restart();
}

void Modulator::stop(Sink &out) {
  (void)out; // the CCs stay where they are
}

void Modulator::reset(Sink &out) {
  (void)out;
  held_ = 0;
  pending_ = 0;
}

// --- LFO ---------------------------------------------------------------------

namespace {
const uint16_t kLfoCycle[] = {6, 12, 24, 48, 96, 192, 384, 768, 1536};
const char *const kLfoCycleLabels[] = {"1/16",  "1/8",   "1/4",
                                       "1/2",   "1 bar", "2 bars",
                                       "4 bars", "8 bars", "16 bar"};
const ParamInfo kLfoParams[] = {
    COMMON_PARAMS(102),
    {"Cycle", 0, 8, 4, kLfoCycleLabels},
    {"Shape", 0, 127, 0, nullptr},
    {"ShpSprd", -64, 63, 0, nullptr},
    {"Phase", -64, 63, 0, nullptr},
    {"Couple", -64, 63, 0, nullptr},
    {"Rate B", 0, POLYLFO_FREQ_MULT_LAST - 1, POLYLFO_FREQ_MULT_NONE,
     kPolyLfoFreqMultLabels},
    {"Rate C", 0, POLYLFO_FREQ_MULT_LAST - 1, POLYLFO_FREQ_MULT_NONE,
     kPolyLfoFreqMultLabels},
    {"Rate D", 0, POLYLFO_FREQ_MULT_LAST - 1, POLYLFO_FREQ_MULT_NONE,
     kPolyLfoFreqMultLabels},
    {"Retrig", 0, 1, 0, kOffOn},
};
} // namespace

LfoMod::LfoMod() {
  setParams(kLfoParams, sizeof(kLfoParams) / sizeof(kLfoParams[0]));
  lfo_.set_attenuation(65535);
  for (uint8_t i = kNumCommon; i < numParams(); i++) changed(i);
}

void LfoMod::changed(uint8_t i) {
  int16_t v = values_[i];
  switch (i) {
  case SHAPE: lfo_.set_shape(wide(v)); break;
  case SHAPE_SPREAD: lfo_.set_shape_spread((uint16_t)(centred(v) - 1)); break;
  case PHASE: lfo_.set_spread(centred(v)); break;
  case COUPLING: lfo_.set_coupling(centred(v)); break;
  case DIV_B: lfo_.set_freq_div_b((PolyLfoFreqMultipliers)v); break;
  case DIV_C: lfo_.set_freq_div_c((PolyLfoFreqMultipliers)v); break;
  case DIV_D: lfo_.set_freq_div_d((PolyLfoFreqMultipliers)v); break;
  default: break;
  }
}

void LfoMod::step(uint8_t gate) {
  bool reset = resetPhase_ ||
               (values_[RETRIG] && (gate & CONTROL_GATE_RISING));
  resetPhase_ = false;
  lfo_.Render(0xffffffffu / kLfoCycle[values_[RATE]] + 1, reset);
}

// --- Envelope ----------------------------------------------------------------

namespace {
const char *const kEnvModes[] = {"ADSR", "AD", "AR", "Loop"};
const ParamInfo kEnvParams[] = {
    COMMON_PARAMS(102),
    {"Mode", 0, 3, EnvMod::ADSR, kEnvModes},
    {"Attack", 0, kNumLengths - 1, 4, kLengthLabels},
    {"Decay", 0, kNumLengths - 1, 6, kLengthLabels},
    {"Sustain", 0, 127, 64, nullptr},
    {"Release", 0, kNumLengths - 1, 6, kLengthLabels},
    {"A shape", 0, ENV_SHAPE_LAST - 1, ENV_SHAPE_QUARTIC, kEnvShapeLabels},
    {"D shape", 0, ENV_SHAPE_LAST - 1, ENV_SHAPE_EXPONENTIAL, kEnvShapeLabels},
    {"R shape", 0, ENV_SHAPE_LAST - 1, ENV_SHAPE_EXPONENTIAL, kEnvShapeLabels},
};
} // namespace

EnvMod::EnvMod() {
  setParams(kEnvParams, sizeof(kEnvParams) / sizeof(kEnvParams[0]));
  changed(MODE);
}

void EnvMod::changed(uint8_t i) {
  if (i < kNumCommon) return;
  env_.set_attack_shape((EnvelopeShape)values_[ATTACK_SHAPE]);
  env_.set_decay_shape((EnvelopeShape)values_[DECAY_SHAPE]);
  env_.set_release_shape((EnvelopeShape)values_[RELEASE_SHAPE]);
  env_.set_honour_falling_gate(true);
  uint16_t a = kLengthTicks[values_[ATTACK]];
  uint16_t d = kLengthTicks[values_[DECAY]];
  uint16_t r = kLengthTicks[values_[RELEASE]];
  switch (values_[MODE]) {
  case ADSR: env_.set_adsr(a, d, (uint16_t)(values_[SUSTAIN] * 258), r); break;
  case AD: env_.set_ad(a, d, 0, 0); break;
  case AR: env_.set_ar(a, r); break;
  case LOOP: env_.set_ad(a, d, 0, 2); break;
  }
}

// --- Chaos -------------------------------------------------------------------

namespace {
const char *const kResetLabels[] = {"Off", "Start", "Note"};
const ParamInfo kChaosParams[] = {
    COMMON_PARAMS(102),
    {"Speed", 0, 127, 48, nullptr},
    {"Rho/c", 4, 127, 63, nullptr},
    {"Out A", 0, LORENZ_OUTPUT_LAST - 1, LORENZ_X, kLorenzOutputLabels},
    {"Out B", 0, LORENZ_OUTPUT_LAST - 1, LORENZ_Y, kLorenzOutputLabels},
    {"Out C", 0, LORENZ_OUTPUT_LAST - 1, ROSSLER_X, kLorenzOutputLabels},
    {"Out D", 0, LORENZ_OUTPUT_LAST - 1, ROSSLER_Y, kLorenzOutputLabels},
    {"Reset", 0, 2, ChaosMod::RESET_START, kResetLabels},
};
// Gain (x/16) and centre per output so each roughly fills 0..65535
const uint8_t kChaosGain[LORENZ_OUTPUT_LAST] = {32, 22, 32, 40, 40, 64};
const bool kChaosCentred[LORENZ_OUTPUT_LAST] = {true, true, false,
                                                true, true, false};
} // namespace

ChaosMod::ChaosMod() {
  setParams(kChaosParams, sizeof(kChaosParams) / sizeof(kChaosParams[0]));
  changed(RHO);
}

void ChaosMod::changed(uint8_t i) {
  if (i == RHO) lorenz_.set_rho((int16_t)((values_[RHO] + 1) * 256 - 1));
}

void ChaosMod::restart() {
  if (values_[RESET] == RESET_START) lorenz_.Init();
}

void ChaosMod::step(uint8_t gate) {
  if (values_[RESET] == RESET_NOTE && (gate & CONTROL_GATE_RISING)) {
    lorenz_.Init();
  }
  // Speed 0..127 covers the useful top of the rate table: from about one
  // orbit per 8 bars to several per beat at 120 BPM.
  uint8_t rate = (uint8_t)(144 + values_[SPEED] * 111 / 127);
  for (uint8_t s = 0; s < kSubsteps; s++) lorenz_.Process(rate, 5);
}

uint16_t ChaosMod::output(uint8_t i) const {
  uint8_t which = (uint8_t)values_[OUT_A + i];
  int32_t v = lorenz_.value(which);
  if (kChaosCentred[which]) {
    v = 32768 + ((v - 32768) * kChaosGain[which] >> 4);
  } else {
    v = v * kChaosGain[which] >> 4;
  }
  return (uint16_t)(v < 0 ? 0 : v > 65535 ? 65535 : v);
}

// --- Balls -------------------------------------------------------------------

namespace {
const ParamInfo kBallsParams[] = {
    COMMON_PARAMS(102),
    {"Gravity", 0, 127, 64, nullptr},
    {"Bounce", 0, 127, 90, nullptr},
    {"Height", 0, 127, 127, nullptr},
    {"Throw", -64, 63, 0, nullptr},
    {"Repeat", 0, 16, 0, nullptr},
};
} // namespace

BallsMod::BallsMod() {
  setParams(kBallsParams, sizeof(kBallsParams) / sizeof(kBallsParams[0]));
  for (uint8_t i = kNumCommon; i < numParams(); i++) changed(i);
}

void BallsMod::changed(uint8_t i) {
  int16_t v = values_[i];
  switch (i) {
  case GRAVITY: ball_.set_gravity((uint16_t)((127 - v) * 400)); break;
  case BOUNCE: ball_.set_bounce_loss(wide((int16_t)(127 - v))); break;
  case HEIGHT: ball_.set_initial_amplitude(wide(v)); break;
  case THROW: ball_.set_initial_velocity((int16_t)(v * 512)); break;
  case REPEAT: ball_.set_retrigger_bounces((uint8_t)v); break;
  default: break;
  }
}

void BallsMod::step(uint8_t gate) {
  uint8_t control = (throw_ || (gate & CONTROL_GATE_RISING))
                        ? CONTROL_GATE_RISING
                        : 0;
  throw_ = false;
  int32_t v = 0;
  for (uint8_t s = 0; s < kSubsteps; s++) {
    v = ball_.Process(control);
    control = 0;
  }
  value_ = (uint16_t)(v * 2 + (v >> 14));
}

// --- Fade --------------------------------------------------------------------

namespace {
const char *const kFadeModes[] = {"Once", "PingPong", "Loop"};
const char *const kFadeTriggers[] = {"Start", "Note", "Both"};
const ParamInfo kFadeParams[] = {
    COMMON_PARAMS(102),
    {"Length", 0, kNumLengths - 1, 8, kLengthLabels},
    {"Shape", 0, ENV_SHAPE_LAST - 1, ENV_SHAPE_LINEAR, kEnvShapeLabels},
    {"Mode", 0, 2, FadeMod::ONCE, kFadeModes},
    {"Trigger", 0, 2, FadeMod::ON_START, kFadeTriggers},
};
} // namespace

FadeMod::FadeMod() {
  setParams(kFadeParams, sizeof(kFadeParams) / sizeof(kFadeParams[0]));
}

void FadeMod::begin() {
  up_ = true;
  fresh_ = true; // the first tick sends the start value
  fade_.start(0, 65535, kLengthTicks[values_[LENGTH]],
              (EnvelopeShape)values_[SHAPE]);
}

void FadeMod::restart() {
  if (values_[TRIGGER] != ON_NOTE) {
    begin();
  } else {
    fade_.set(0);
  }
}

void FadeMod::step(uint8_t gate) {
  if (values_[TRIGGER] != ON_START && (gate & CONTROL_GATE_RISING)) {
    begin();
  }
  if (!fade_.active()) {
    uint32_t len = kLengthTicks[values_[LENGTH]];
    if (values_[MODE] == PING_PONG && len) {
      up_ = !up_;
      fade_.retarget(up_ ? 65535 : 0, len, (EnvelopeShape)values_[SHAPE]);
    } else if (values_[MODE] == LOOP && len && fade_.value() == 65535) {
      begin();
    }
  }
  if (fresh_) {
    fresh_ = false;
  } else {
    fade_.Process();
  }
}

} // namespace midifx
