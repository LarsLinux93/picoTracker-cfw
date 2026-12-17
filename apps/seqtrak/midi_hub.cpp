// Copyright 2026 the picoTracker SEQTRAK firmware authors.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "midi_hub.h"
#include "midi_uart.h"
#include "pico/time.h"
#include "pt/midi.h"
#include "usb_device.h"

namespace hub {

namespace {

class PortOutput : public midifx::Output {
public:
  void send(uint8_t port, const midifx::Msg &m) override {
    uint8_t bytes[3] = {m.status, m.data1, m.data2};
    uint32_t n = 1 + m.dataBytes();
    if (port == USB) {
      usb_midi_write(bytes, n);
    } else if (port == TRS) {
      // Blocking, about 0.32 ms per byte at 31250 baud. The real-time MIDI
      // engine on core 1 (later step) will take this off the main loop.
      midi_uart_write(bytes, n);
    }
  }
};

// Built on first use, so pages may use the router from their constructors.
midifx::Router &routerInstance() {
  static PortOutput output;
  static midifx::Router router(output);
  return router;
}
pt::midi::Parser parsers[NUM_PORTS];
Clocked *clocked[4] = {};
bool sendClockOut = true;

void sendRealtime(uint8_t b) { usb_midi_write(&b, 1); }

// Transport to the router and everything else that follows it
void doClock() {
  routerInstance().clock();
  for (Clocked *c : clocked) {
    if (c) c->clock();
  }
}
void doStart() {
  for (Clocked *c : clocked) {
    if (c) c->start();
  }
  routerInstance().start();
}
void doStop() {
  routerInstance().stop();
  for (Clocked *c : clocked) {
    if (c) c->stop();
  }
}
Listener listener = nullptr;

ClockSource source = CLOCK_SEQTRAK;
uint16_t tempo = 120;
bool internalRunning = false;
repeating_timer_t timer;
volatile uint32_t ticksDue = 0;

bool onTimer(repeating_timer_t *) {
  ticksDue++;
  return true;
}

void onEvent(uint8_t port, const pt::midi::Event &e) {
  if (e.kind != pt::midi::EV_MESSAGE) {
    return; // SysEx is not routed
  }
  uint8_t s = e.status();
  if (s >= 0xF8) {
    if (port != USB || source != CLOCK_SEQTRAK) {
      return;
    }
    if (s == 0xF8) {
      doClock();
    } else if (s == 0xFA || s == 0xFB) {
      doStart();
    } else if (s == 0xFC) {
      doStop();
    }
    return;
  }
  if (s >= 0xF0) {
    return;
  }
  midifx::Msg m = {s, e.len > 1 ? e.bytes[1] : (uint8_t)0,
                   e.len > 2 ? e.bytes[2] : (uint8_t)0};
  routerInstance().input(port, m);
}

void feed(uint8_t port, uint8_t b) {
  if (listener) {
    listener(port, b);
  }
  pt::midi::Event e;
  if (parsers[port].feed(b, e)) {
    onEvent(port, e);
  }
}

} // namespace

void init() {}

void task() {
  uint8_t p[4];
  while (usb_midi_read_packet(p)) {
    int n = pt::midi::usbPacketLength(p[0]);
    for (int i = 0; i < n; i++) {
      feed(USB, p[1 + i]);
    }
  }
  uint8_t b;
  while (midi_uart_read_byte(&b)) {
    feed(TRS, b);
  }
  while (internalRunning && ticksDue) {
    ticksDue--;
    if (sendClockOut) sendRealtime(0xF8);
    doClock();
  }
}

midifx::Router &router() { return routerInstance(); }
void setListener(Listener l) { listener = l; }

ClockSource clockSource() { return source; }

void setClockSource(ClockSource s) {
  if (s == source) {
    return;
  }
  stopInternal();
  doStop();
  source = s;
}

uint16_t bpm() { return tempo; }

void setBpm(uint16_t b) {
  tempo = b < 40 ? 40 : (b > 240 ? 240 : b);
  if (internalRunning) {
    cancel_repeating_timer(&timer);
    add_repeating_timer_us(-(int64_t)(2500000 / tempo), onTimer, nullptr,
                           &timer);
  }
}

void startInternal() {
  if (source != CLOCK_INTERNAL || internalRunning) {
    return;
  }
  ticksDue = 0;
  internalRunning = true;
  if (sendClockOut) sendRealtime(0xFA);
  doStart();
  // 24 ticks per quarter note: 60 s / bpm / 24 = 2.5 s / bpm
  add_repeating_timer_us(-(int64_t)(2500000 / tempo), onTimer, nullptr,
                         &timer);
}

void stopInternal() {
  if (!internalRunning) {
    return;
  }
  cancel_repeating_timer(&timer);
  internalRunning = false;
  if (sendClockOut) sendRealtime(0xFC);
  doStop();
}

bool running() { return routerInstance().running(); }

bool clockOut() { return sendClockOut; }
void setClockOut(bool on) { sendClockOut = on; }

void addClocked(Clocked *c) {
  for (Clocked *&slot : clocked) {
    if (!slot) {
      slot = c;
      return;
    }
  }
}

} // namespace hub
