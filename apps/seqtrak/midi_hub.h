// Copyright 2026 the picoTracker SEQTRAK firmware authors.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// MIDI hub: reads USB (the SEQTRAK) and TRS MIDI in on every main-loop pass,
// whatever page is open, and feeds the effect router. Pages that want to see
// the raw input too (the monitor) register a listener.
#pragma once
#include "midifx/router.h"
#include <stdint.h>

namespace hub {

enum Port : uint8_t { USB = 0, TRS = 1, NUM_PORTS };

enum ClockSource : uint8_t {
  CLOCK_SEQTRAK, // follow the SEQTRAK's MIDI clock and start/stop
  CLOCK_INTERNAL // the picoTracker's own clock (not sent anywhere)
};

void init();       // call once after pt::init()
void task();       // background task: register with pt::setBackgroundTask()

midifx::Router &router();

// Raw input bytes, per port, for pages that show them (nullptr: none)
typedef void (*Listener)(uint8_t port, uint8_t byte);
void setListener(Listener l);

ClockSource clockSource();
void setClockSource(ClockSource s);
uint16_t bpm();
void setBpm(uint16_t bpm); // 40..240, internal clock
void startInternal();
void stopInternal();
bool running(); // the router's transport

// With the own clock running, also send clock, start and stop to the
// SEQTRAK, so it follows the picoTracker (hardware check H6).
bool clockOut();
void setClockOut(bool on);

// Something else driven by the same transport as the router (song mode).
class Clocked {
public:
  virtual ~Clocked() {}
  virtual void clock() = 0;
  virtual void start() = 0;
  virtual void stop() = 0;
};
void addClocked(Clocked *c); // up to 4

} // namespace hub
