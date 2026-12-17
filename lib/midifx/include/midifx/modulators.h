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
//
// Modulators: effects that send control changes, driven by MIDI clock, for
// automation. Each wraps a source from lib/modgen (MIT, ported from
// Ornament & Crime and Mutable Instruments):
//
//   LFO    four-output wavetable LFO (O_C "Quadraturia"), cycle in bars
//   Env    multistage envelope (O_C "Piqued"), gated by incoming notes
//   Chaos  Lorenz / Rössler attractors (O_C "Lorenz")
//   Balls  bouncing ball, thrown by each incoming note (O_C "Dialectic Ping Pong")
//   Fade   one ramp from Min to Max, on start or on a note
//
// All share the first six parameters: the CC number, its channel, the range
// (Min..Max; Min above Max inverts) and up to four outputs, placed on
// consecutive channels (Ch, Ch+1, ...) or consecutive CCs (CC, CC+1, ...).
// A CC is sent only when its value changes, at most once per clock tick,
// and only while the clock runs. Notes and other messages pass through.
//
// The route's "to" channel, when set, overrides the modulator's channel;
// set it to "same" to spread outputs over channels.
#pragma once
#include "midifx/effect.h"
#include "modgen/bouncing_ball.h"
#include "modgen/envelope.h"
#include "modgen/fade.h"
#include "modgen/lorenz.h"
#include "modgen/poly_lfo.h"

namespace midifx {

class Modulator : public Effect {
public:
  enum Common { CC, CHANNEL, MIN, MAX, OUTS, NEXT, kNumCommon };
  static const uint8_t kMaxOutputs = 4;

  void process(const Msg &m, Sink &out) override;
  void tick(Sink &out) override;
  void start(Sink &out) override;
  void stop(Sink &out) override;
  void reset(Sink &out) override;

  // Last value sent on output i, 0..127, or -1 before the first.
  int8_t lastSent(uint8_t i) const {
    return i < kMaxOutputs && last_[i] < 128 ? (int8_t)last_[i] : -1;
  }

protected:
  // One clock tick; gate holds modgen::CONTROL_GATE* flags.
  virtual void step(uint8_t gate) = 0;
  // Output i (0..outputs()-1), 0..65535.
  virtual uint16_t output(uint8_t i) const = 0;
  // Transport start.
  virtual void restart() {}

  uint8_t outputs() const { return (uint8_t)values_[OUTS]; }

private:
  void send(Sink &out);

  uint8_t held_ = 0;
  uint8_t pending_ = 0; // gate edges since the last tick
  uint8_t last_[kMaxOutputs] = {0xFF, 0xFF, 0xFF, 0xFF};
};

class LfoMod : public Modulator {
public:
  enum Param {
    RATE = kNumCommon, SHAPE, SHAPE_SPREAD, PHASE, COUPLING, DIV_B, DIV_C,
    DIV_D, RETRIG
  };
  LfoMod();
  const char *name() const override { return "LFO"; }

protected:
  void step(uint8_t gate) override;
  uint16_t output(uint8_t i) const override { return lfo_.dac_code(i); }
  void restart() override { resetPhase_ = true; }
  void changed(uint8_t i) override;

private:
  modgen::PolyLfo lfo_;
  bool resetPhase_ = true;
};

class EnvMod : public Modulator {
public:
  enum Param {
    MODE = kNumCommon, ATTACK, DECAY, SUSTAIN, RELEASE, ATTACK_SHAPE,
    DECAY_SHAPE, RELEASE_SHAPE
  };
  enum Mode { ADSR, AD, AR, LOOP };
  EnvMod();
  const char *name() const override { return "Envelope"; }

protected:
  void step(uint8_t gate) override { value_ = env_.Process(gate); }
  uint16_t output(uint8_t) const override {
    return (uint16_t)(value_ * 2 + (value_ >> 14));
  }
  void changed(uint8_t i) override;

private:
  modgen::MultistageEnvelope env_;
  uint16_t value_ = 0;
};

class ChaosMod : public Modulator {
public:
  enum Param { SPEED = kNumCommon, RHO, OUT_A, OUT_B, OUT_C, OUT_D, RESET };
  enum Reset { RESET_OFF, RESET_START, RESET_NOTE };
  static const uint8_t kSubsteps = 16;
  ChaosMod();
  const char *name() const override { return "Chaos"; }

protected:
  void step(uint8_t gate) override;
  uint16_t output(uint8_t i) const override;
  void restart() override;
  void changed(uint8_t i) override;

private:
  modgen::LorenzGenerator lorenz_;
};

class BallsMod : public Modulator {
public:
  enum Param { GRAVITY = kNumCommon, BOUNCE, HEIGHT, THROW, REPEAT };
  static const uint8_t kSubsteps = 32;
  BallsMod();
  const char *name() const override { return "Balls"; }

protected:
  void step(uint8_t gate) override;
  uint16_t output(uint8_t) const override { return value_; }
  void restart() override { throw_ = true; }
  void changed(uint8_t i) override;

private:
  modgen::BouncingBall ball_;
  uint16_t value_ = 0;
  bool throw_ = false;
};

class FadeMod : public Modulator {
public:
  enum Param { LENGTH = kNumCommon, SHAPE, MODE, TRIGGER };
  enum Mode { ONCE, PING_PONG, LOOP };
  enum Trigger { ON_START, ON_NOTE, ON_BOTH };
  FadeMod();
  const char *name() const override { return "Fade"; }

protected:
  void step(uint8_t gate) override;
  uint16_t output(uint8_t) const override { return fade_.value(); }
  void restart() override;

private:
  void begin();
  modgen::Fade fade_;
  bool up_ = true;
  bool fresh_ = false;
};

// Segment and fade lengths, in clock ticks
static const uint8_t kNumLengths = 13;
extern const uint16_t kLengthTicks[kNumLengths];
extern const char *const kLengthLabels[kNumLengths];

} // namespace midifx
