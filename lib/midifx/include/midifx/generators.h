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
// Note generators: effects that play notes on the clock. Each wraps a
// source from lib/modgen, ported from Ornament & Crime:
//
//   Turing    looping shift register with a chance to flip bits ("Turing machine")
//   Euclid    Euclidean rhythm on one note
//   ASR       analog shift register: incoming melody copied to up to 4 voices
//             later ("CopierMaschine")
//   Triads    chords moved by neo-Riemannian transforms ("Harrington 1200")
//   Bytebeat  8-bit equations of a counter, turned into a melody
//
// All share the first five parameters: output channel, step length, gate
// length, velocity and Thru (whether incoming messages pass on). Melodic
// generators place notes on a scale. Each holds its own notes and releases
// them after the gate time, on stop and on reset.
#pragma once
#include "midifx/effect.h"
#include "modgen/bytebeat.h"
#include "modgen/euclid.h"
#include "modgen/shift_register.h"
#include "modgen/tonnetz.h"
#include "modgen/turing.h"

namespace midifx {

class NoteGenerator : public Effect {
public:
  enum Common { CHANNEL, STEP, GATE, VELOCITY, THRU, kNumCommon };

  void process(const Msg &m, Sink &out) override;
  void tick(Sink &out) override;
  void start(Sink &out) override;
  void reset(Sink &out) override;

protected:
  // One step of the generator; play notes with play().
  virtual void step(Sink &out) = 0;
  // Transport start: back to the beginning.
  virtual void restart() {}
  // Incoming note-on (before Thru).
  virtual void input(uint8_t note) { (void)note; }

  void play(Sink &out, uint8_t channel, uint8_t note, uint8_t velocity);
  uint8_t channel() const { return (uint8_t)(values_[CHANNEL] - 1); }
  uint8_t velocity() const { return (uint8_t)values_[VELOCITY]; }
  // v in 0..max placed between low and low + range, on root/scale
  static uint8_t pitch(uint32_t v, uint32_t max, int16_t low, int16_t range,
                       uint8_t root, uint8_t scale);

private:
  struct Sounding {
    uint8_t channel, note;
    uint16_t ticks; // 0 = free
  };
  static const uint8_t kMaxSounding = 12;
  void releaseAll(Sink &out);

  Sounding sounding_[kMaxSounding] = {};
  uint16_t tick_ = 0;
};

class TuringGen : public NoteGenerator {
public:
  enum Param { ROOT = kNumCommon, SCALE, LOW, RANGE, LENGTH, CHANCE, RHYTHM };
  TuringGen();
  const char *name() const override { return "Turing"; }

protected:
  void step(Sink &out) override;
  void changed(uint8_t i) override;

private:
  modgen::TuringShiftRegister turing_;
};

class EuclidGen : public NoteGenerator {
public:
  enum Param { STEPS = kNumCommon, BEATS, ROTATE, NOTE, ACCENT };
  EuclidGen();
  const char *name() const override { return "Euclid"; }

protected:
  void step(Sink &out) override;
  void restart() override { pos_ = 0; }

private:
  uint8_t pos_ = 0;
};

class AsrGen : public NoteGenerator {
public:
  enum Param {
    ROOT = kNumCommon, SCALE, SOURCE, INDEX, SPACING, FREEZE, HOLD,
    TRANSPOSE, OUTS, NEXT
  };
  enum Source { SOURCE_INPUT, SOURCE_TURING };
  AsrGen();
  const char *name() const override { return "ASR"; }

protected:
  void step(Sink &out) override;
  void restart() override;
  void input(uint8_t note) override { last_ = note; }

private:
  modgen::ShiftRegister asr_;
  modgen::TuringShiftRegister turing_;
  int16_t last_ = -1;
};

class TriadGen : public NoteGenerator {
public:
  enum Param {
    ROOT = kNumCommon, START, T1, T2, T3, T4, INVERSION, FOLLOW, BASS
  };
  TriadGen();
  const char *name() const override { return "Triads"; }

protected:
  void step(Sink &out) override;
  void restart() override;
  void input(uint8_t note) override;

private:
  modgen::TonnetzState state_;
  uint8_t slot_ = 0;
  int16_t followed_ = -1;
  uint32_t rng_ = 0x9E3779B9u;
};

class ByteBeatGen : public NoteGenerator {
public:
  enum Param {
    ROOT = kNumCommon, SCALE, LOW, RANGE, EQUATION, P0, P1, P2, STRIDE, LOOP,
    REST
  };
  ByteBeatGen();
  const char *name() const override { return "Bytebeat"; }

protected:
  void step(Sink &out) override;
  void restart() override { bb_.Reset(); }
  void changed(uint8_t i) override;

private:
  modgen::ByteBeat bb_;
};

} // namespace midifx
