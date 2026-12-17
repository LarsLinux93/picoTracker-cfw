// Copyright 2011 Emilie Gillet.
//
// Author: Emilie Gillet (emilie.o.gillet@gmail.com)
// From midipal (https://github.com/pichenettes/midipal).
// Ported to the picoTracker SEQTRAK firmware, 2026.
// Port of event_scheduler.h/.cc: a class instead of a static singleton, and
//   Due() replaces app.cc's SendScheduledNotes() loop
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
// Event list. I apologize for not using a smarter data structure - the
// insertion of an item in the queue is O(n) while it should be O(log n).
//
// Entries are notes to send a number of MIDI clock ticks from now. Each tick:
// send every entry that is due (Due()), then call Tick().
#pragma once
#include <stdint.h>

namespace midifx {

static const uint8_t kEventSchedulerSize = 90;
static const uint8_t kSchedFreeSlot = 0xff;
static const uint8_t kSchedZombieSlot = 0xfe;

struct SchedulerEntry {
  uint8_t note; // 0xff for free slot
  uint8_t velocity; // 0 for note off
  uint8_t when;
  uint8_t next;
  uint8_t tag;
  uint8_t channel; // picoTracker: the channel to send on
};

class EventScheduler {
public:
  EventScheduler() { Init(); }
  void Init();
  // Decrement every entry's time; drops entries that were due.
  void Tick();
  void Schedule(uint8_t channel, uint8_t note, uint8_t velocity, uint8_t when,
                uint8_t tag = 0);
  // Marks matching entries as removed; returns how many.
  uint8_t Remove(uint8_t note, uint8_t velocity);
  const SchedulerEntry &entry(uint8_t address) const {
    return entries_[address];
  }
  uint8_t root() const { return root_ptr_; }
  uint8_t size() const { return size_; }
  bool overflow() const { return size() >= kEventSchedulerSize - 8; }

  // Calls fn(entry) for every entry due now (when == 0), skipping removed
  // ones, in time order.
  template <typename Fn> void Due(Fn fn) const {
    uint8_t current = root_ptr_;
    while (current) {
      const SchedulerEntry &e = entries_[current];
      if (e.when) {
        break;
      }
      if (e.note != kSchedZombieSlot) {
        fn(e);
      }
      current = e.next;
    }
  }

private:
  SchedulerEntry entries_[kEventSchedulerSize];
  uint8_t root_ptr_;
  uint8_t size_;
};

} // namespace midifx
