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
// MIDI router: routes take channel messages from one port (and channel),
// pass them through a chain of effects and send the result to a port (and
// channel). Ports are numbers chosen by the app, for example 0 = SEQTRAK
// (USB), 1 = TRS.
//
//   TRS in, ch 1  -> [Scale, Arpeggio] -> USB ch 9    (keyboard into SYNTH 2)
//   USB ch 8      -> [Delay]           -> USB ch 9    (SYNTH 1 echoed on SYNTH 2)
//   USB ch 10     -> []                -> TRS ch 1    (DX track on an external synth)
//
// A message goes to every route that matches it; one that matches none is
// dropped. The router remembers which notes each route has sent, so stop()
// and panic() can release them all: no hanging notes when the transport
// stops or a route changes.
//
// The router does not forward MIDI clock; the app decides where clock goes.
#pragma once
#include "midifx/effect.h"

namespace midifx {

// The app sends the router's output to its ports.
class Output {
public:
  virtual ~Output() {}
  virtual void send(uint8_t port, const Msg &m) = 0;
};

static const uint8_t kMaxRoutes = 8;
static const uint8_t kMaxChain = 4;
static const int8_t kAnyChannel = -1;  // source: every channel
static const int8_t kSameChannel = -1; // destination: keep the channel

struct RouteConfig {
  bool enabled = false;
  uint8_t srcPort = 0;
  int8_t srcChannel = kAnyChannel; // 0..15 or kAnyChannel
  uint8_t dstPort = 0;
  int8_t dstChannel = kSameChannel; // 0..15 or kSameChannel
};

class Router {
public:
  explicit Router(Output &out);

  // Routes. Changing a route releases its notes first.
  const RouteConfig &route(uint8_t r) const { return routes_[r].config; }
  void setRoute(uint8_t r, const RouteConfig &config);

  // Effects are owned by the app; the chain holds pointers.
  uint8_t chainLength(uint8_t r) const { return routes_[r].count; }
  Effect *effect(uint8_t r, uint8_t slot) const;
  bool addEffect(uint8_t r, Effect *fx);   // at the end of the chain
  Effect *removeEffect(uint8_t r, uint8_t slot); // released, then removed

  // Input from the app
  void input(uint8_t port, const Msg &m);
  void clock();  // one MIDI clock tick (24 per quarter note)
  void start();
  void stop();   // effects stop, their routes' sounding notes are released
  void panic();  // reset every effect and release every note
  bool running() const { return running_; }

  // Notes currently sounding through route r (for display)
  uint8_t soundingNotes(uint8_t r) const;

private:
  struct Route;

  // Sink between chain slots; slot == count means the route's output.
  class Link : public Sink {
  public:
    Router *router = nullptr;
    Route *route = nullptr;
    uint8_t slot = 0;
    void emit(const Msg &m) override;
  };

  struct Route {
    RouteConfig config;
    Effect *chain[kMaxChain] = {};
    uint8_t count = 0;
    Link links[kMaxChain + 1];
    uint8_t held[16][16] = {}; // bit per note per channel sent to dstPort
  };

  void feed(Route &route, uint8_t slot, const Msg &m);
  void deliver(Route &route, Msg m);
  void release(Route &route);
  bool matches(const Route &route, uint8_t port, const Msg &m) const;

  Output &out_;
  Route routes_[kMaxRoutes];
  bool running_ = false;
};

} // namespace midifx
