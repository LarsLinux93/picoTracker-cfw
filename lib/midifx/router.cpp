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
#include "midifx/router.h"

namespace midifx {

Router::Router(Output &out) : out_(out) {
  for (Route &r : routes_) {
    for (uint8_t i = 0; i <= kMaxChain; i++) {
      r.links[i].router = this;
      r.links[i].route = &r;
      r.links[i].slot = i;
    }
  }
}

void Router::Link::emit(const Msg &m) { router->feed(*route, slot, m); }

void Router::feed(Route &route, uint8_t slot, const Msg &m) {
  if (slot >= route.count) {
    deliver(route, m);
  } else {
    route.chain[slot]->process(m, route.links[slot + 1]);
  }
}

void Router::deliver(Route &route, Msg m) {
  const RouteConfig &c = route.config;
  if (c.dstChannel != kSameChannel) {
    m.status = (uint8_t)((m.status & 0xF0) | (c.dstChannel & 0x0F));
  }
  if (m.isNote()) {
    uint8_t ch = m.channel();
    uint8_t byte = m.data1 >> 3, bit = (uint8_t)(1u << (m.data1 & 7));
    if (m.isNoteOn()) {
      route.held[ch][byte] |= bit;
    } else {
      route.held[ch][byte] &= (uint8_t)~bit;
    }
  }
  out_.send(c.dstPort, m);
}

void Router::release(Route &route) {
  for (uint8_t ch = 0; ch < 16; ch++) {
    for (uint8_t b = 0; b < 16; b++) {
      uint8_t bits = route.held[ch][b];
      for (uint8_t i = 0; bits && i < 8; i++) {
        if (bits & (1u << i)) {
          out_.send(route.config.dstPort, Msg::noteOff(ch, b * 8 + i));
        }
      }
      route.held[ch][b] = 0;
    }
  }
}

void Router::setRoute(uint8_t r, const RouteConfig &config) {
  if (r >= kMaxRoutes) {
    return;
  }
  Route &route = routes_[r];
  for (uint8_t i = 0; i < route.count; i++) {
    route.chain[i]->reset(route.links[i + 1]);
  }
  release(route);
  route.config = config;
}

Effect *Router::effect(uint8_t r, uint8_t slot) const {
  if (r >= kMaxRoutes || slot >= routes_[r].count) {
    return nullptr;
  }
  return routes_[r].chain[slot];
}

bool Router::addEffect(uint8_t r, Effect *fx) {
  if (r >= kMaxRoutes || !fx || routes_[r].count >= kMaxChain) {
    return false;
  }
  Route &route = routes_[r];
  uint8_t slot = route.count++;
  route.chain[slot] = fx;
  if (running_) {
    fx->start(route.links[slot + 1]);
  }
  return true;
}

Effect *Router::removeEffect(uint8_t r, uint8_t slot) {
  if (r >= kMaxRoutes || slot >= routes_[r].count) {
    return nullptr;
  }
  Route &route = routes_[r];
  Effect *fx = route.chain[slot];
  fx->reset(route.links[slot + 1]);
  release(route);
  for (uint8_t i = slot; i + 1 < route.count; i++) {
    route.chain[i] = route.chain[i + 1];
  }
  route.count--;
  return fx;
}

bool Router::matches(const Route &route, uint8_t port, const Msg &m) const {
  const RouteConfig &c = route.config;
  return c.enabled && c.srcPort == port &&
         (c.srcChannel == kAnyChannel || c.srcChannel == m.channel());
}

void Router::input(uint8_t port, const Msg &m) {
  if (m.status < 0x80 || m.status >= 0xF0) {
    return; // channel messages only
  }
  for (Route &route : routes_) {
    if (matches(route, port, m)) {
      feed(route, 0, m);
    }
  }
}

void Router::clock() {
  if (!running_) {
    return;
  }
  for (Route &route : routes_) {
    if (!route.config.enabled) {
      continue;
    }
    for (uint8_t i = 0; i < route.count; i++) {
      route.chain[i]->tick(route.links[i + 1]);
    }
  }
}

void Router::start() {
  running_ = true;
  for (Route &route : routes_) {
    for (uint8_t i = 0; i < route.count; i++) {
      route.chain[i]->start(route.links[i + 1]);
    }
  }
}

void Router::stop() {
  running_ = false;
  for (Route &route : routes_) {
    for (uint8_t i = 0; i < route.count; i++) {
      route.chain[i]->stop(route.links[i + 1]);
    }
    if (route.count) {
      release(route); // a plain thru route keeps held keys sounding
    }
  }
}

void Router::panic() {
  for (Route &route : routes_) {
    for (uint8_t i = 0; i < route.count; i++) {
      route.chain[i]->reset(route.links[i + 1]);
    }
    release(route);
  }
}

uint8_t Router::soundingNotes(uint8_t r) const {
  if (r >= kMaxRoutes) {
    return 0;
  }
  uint8_t n = 0;
  for (uint8_t ch = 0; ch < 16; ch++) {
    for (uint8_t b = 0; b < 16; b++) {
      n += (uint8_t)__builtin_popcount(routes_[r].held[ch][b]);
    }
  }
  return n;
}

} // namespace midifx
