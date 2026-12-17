// Copyright 2011 Emilie Gillet.
//
// Author: Emilie Gillet (emilie.o.gillet@gmail.com)
// From midipal (https://github.com/pichenettes/midipal).
// Ported to the picoTracker SEQTRAK firmware, 2026.
// Port of apps/arpeggiator, delay, scale_processor and chord_memory: each app
//   is now an Effect (see effect.h). The channel, clock-source, tempo and
//   groove settings are gone: the router picks the channel and the
//   picoTracker supplies the clock. Settings are Effect parameters.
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
#pragma once
#include "midifx/effect.h"
#include "midifx/note_stack.h"
#include "midifx/scheduler.h"

namespace midifx {

// Arpeggiator. Holds the notes it receives and plays them one step at a
// time. Needs a running clock.
class Arpeggiator : public Effect {
public:
  enum Param { DIRECTION, OCTAVES, PATTERN, LENGTH, DIVISION, DURATION, LATCH };
  enum Direction { UP, DOWN, UP_DOWN, RANDOM, AS_PLAYED, CHORD };

  Arpeggiator();
  const char *name() const override { return "Arpeggio"; }
  void process(const Msg &m, Sink &out) override;
  void tick(Sink &out) override;
  void start(Sink &out) override;
  void stop(Sink &out) override;
  void reset(Sink &out) override;

protected:
  void changed(uint8_t i) override;

private:
  void SendNote(uint8_t note, uint8_t velocity, Sink &out);
  void StartArpeggio();
  void StepArpeggio();
  void FlushQueue(Sink &out);

  NoteStack note_stack_;
  EventScheduler scheduler_;
  uint8_t channel_ = 0;
  uint8_t running_ = 0;
  uint8_t midi_clock_prescaler_ = 6;
  uint8_t tick_ = 0;
  uint16_t bitmask_ = 1;
  int8_t current_direction_ = 1;
  int8_t current_octave_ = 127;
  int8_t current_step_ = 0;
  uint8_t ignore_note_off_messages_ = 0;
  uint8_t recording_ = 0;
};

// Tempo-synced note delay: repeats each note, with velocity decay,
// transposition and "doppler" (each repeat a bit sooner or later).
// Needs a running clock for the echoes.
class Delay : public Effect {
public:
  enum Param { DIVISION, REPEATS, VELOCITY, TRANSPOSE, DOPPLER };

  Delay();
  const char *name() const override { return "Delay"; }
  void process(const Msg &m, Sink &out) override;
  void tick(Sink &out) override;
  void reset(Sink &out) override;

protected:
  void changed(uint8_t i) override;

private:
  void ScheduleEchoes(uint8_t channel, uint8_t note, uint8_t velocity,
                      uint8_t num_taps);

  EventScheduler scheduler_;
  uint8_t velocity_factor_reverse_log_ = 0;
};

// Scale processor / harmonizer: moves notes onto a scale, transposes them,
// and adds a second voice (fixed interval) and a third (follows the melody:
// mirror, alternate, track, random). Works without a clock.
class ScaleProcessor : public Effect {
public:
  enum Param { ROOT, SCALE, TRANSPOSE, VOICE_1, VOICE_2 };
  enum VoiceMode { OFF, MIRROR, ALTERNATE, TRACK, RANDOM };
  static const uint8_t kDynamicRoot = 24; // root = lowest held note

  ScaleProcessor();
  const char *name() const override { return "Scale"; }
  void process(const Msg &m, Sink &out) override;
  void reset(Sink &out) override;

private:
  struct NoteMapEntry {
    uint8_t note;
    uint8_t value;
  };
  static const uint8_t kNoteMapSize = 32;
  void Put(uint8_t note, uint8_t value);
  NoteMapEntry *Find(uint8_t note);
  void ProcessNoteMessage(uint8_t message, uint8_t channel, uint8_t note,
                          uint8_t velocity, Sink &out);

  NoteStack note_stack_;
  NoteMapEntry note_map_[kNoteMapSize];
  uint8_t lowest_note_ = 0;
  uint8_t previous_note_ = 0;
  uint8_t voice_2_note_ = 0;
  uint8_t flip_ = 0;
};

// Chord memory: every note plays a stored chord, transposed to that note.
// Turn Record on, play the chord (lowest/first note = the root), turn it off.
class ChordMemory : public Effect {
public:
  enum Param { RECORD };
  static const uint8_t kMaxChordNotes = 10;

  ChordMemory();
  const char *name() const override { return "Chord"; }
  void process(const Msg &m, Sink &out) override;

  // The stored chord, for presets. Notes are absolute; the first is the root.
  uint8_t numNotes() const { return num_notes_; }
  const uint8_t *notes() const { return chord_; }
  void setChord(const uint8_t *notes, uint8_t count);

protected:
  void changed(uint8_t i) override;

private:
  void PlayChord(uint8_t type, uint8_t channel, uint8_t note,
                 uint8_t velocity, Sink &out);

  uint8_t num_notes_ = 0;
  uint8_t chord_[kMaxChordNotes] = {};
};

} // namespace midifx
