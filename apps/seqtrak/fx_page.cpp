// Copyright 2026 the picoTracker SEQTRAK firmware authors.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// MIDI FX page: the clock, four routes, and the effects on each route.
// Three levels on one page:
//   routes   UP/DOWN pick the clock row or a route.
//            Clock row: LEFT/RIGHT tempo, ENTER source, PLAY start/stop.
//            Route row: ENTER edit, EDIT on/off.
//   route    UP/DOWN field, LEFT/RIGHT change, ENTER on an effect: its
//            settings. ALT back.
//   effect   UP/DOWN setting, LEFT/RIGHT change. ALT back.
#include "midi_hub.h"
#include "midifx/effects.h"
#include "midifx/generators.h"
#include "midifx/modulators.h"
#include "pages.h"
#include "pt/ui.h"
#include <stdio.h>
#include <string.h>

using namespace pt;

namespace {

const int kRoutes = 4;
const int kSlots = midifx::kMaxChain;

enum FxType {
  FX_NONE, FX_ARP, FX_DELAY, FX_SCALE, FX_CHORD,
  FX_LFO, FX_ENV, FX_CHAOS, FX_BALLS, FX_FADE, // CC modulators
  FX_TURING, FX_EUCLID, FX_ASR, FX_TRIADS, FX_BYTEBEAT, // note generators
  FX_TYPES
};
const char *const kFxNames[FX_TYPES] = {
    "-",   "Arpeggio", "Delay", "Scale", "Chord",
    "LFO", "Envelope", "Chaos", "Balls", "Fade",
    "Turing", "Euclid", "ASR", "Triads", "Bytebeat"};
const char *const kFxShort[FX_TYPES] = {"",    "Arp", "Dly", "Scl", "Chd",
                                        "LFO", "Env", "Cha", "Bal", "Fad",
                                        "Tur", "Euc", "ASR", "Tri", "BB"};

// Every slot owns one instance of each effect, so switching types keeps the
// settings and needs no heap. About 2.8 KB per slot.
struct Slot {
  uint8_t type = FX_NONE;
  midifx::Arpeggiator arp;
  midifx::Delay delay;
  midifx::ScaleProcessor scale;
  midifx::ChordMemory chord;
  midifx::LfoMod lfo;
  midifx::EnvMod env;
  midifx::ChaosMod chaos;
  midifx::BallsMod balls;
  midifx::FadeMod fade;
  midifx::TuringGen turing;
  midifx::EuclidGen euclid;
  midifx::AsrGen asr;
  midifx::TriadGen triads;
  midifx::ByteBeatGen bytebeat;

  midifx::Modulator *modulator() {
    switch (type) {
    case FX_LFO:
      return &lfo;
    case FX_ENV:
      return &env;
    case FX_CHAOS:
      return &chaos;
    case FX_BALLS:
      return &balls;
    case FX_FADE:
      return &fade;
    }
    return nullptr;
  }

  midifx::Effect *effect() {
    switch (type) {
    case FX_ARP:
      return &arp;
    case FX_DELAY:
      return &delay;
    case FX_SCALE:
      return &scale;
    case FX_CHORD:
      return &chord;
    case FX_TURING:
      return &turing;
    case FX_EUCLID:
      return &euclid;
    case FX_ASR:
      return &asr;
    case FX_TRIADS:
      return &triads;
    case FX_BYTEBEAT:
      return &bytebeat;
    }
    return modulator();
  }
};

Slot slots[kRoutes][kSlots];

const char *portName(uint8_t p) { return p == hub::USB ? "SEQ" : "TRS"; }

// Route fields on the route level
enum Field { F_ON, F_FROM, F_FROM_CH, F_TO, F_TO_CH, F_FX1, F_COUNT = F_FX1 + kSlots };
const char *const kFieldNames[F_FX1] = {"Route", "From", "Channel", "To",
                                        "Channel"};

void channelText(int8_t ch, const char *none, char *out, size_t size) {
  if (ch < 0) {
    snprintf(out, size, "%s", none);
  } else if (ch < 11) {
    static const char *const tracks[11] = {"KICK",   "SNARE",   "CLAP",
                                           "HAT 1",  "HAT 2",   "PERC 1",
                                           "PERC 2", "SYNTH 1", "SYNTH 2",
                                           "DX",     "SAMPLER"};
    snprintf(out, size, "%d %s", ch + 1, tracks[ch]);
  } else {
    snprintf(out, size, "%d", ch + 1);
  }
}

class FxPage : public Page {
public:
  FxPage() {
    // Starting routes, all off: a keyboard on TRS into SYNTH 2, SYNTH 1
    // arpeggiated onto SYNTH 2, and the DX track out to an external synth.
    setConfig(0, hub::TRS, midifx::kAnyChannel, hub::USB, 8, false);
    setConfig(1, hub::USB, 7, hub::USB, 8, false);
    slots[1][0].type = FX_ARP;
    setConfig(2, hub::USB, 9, hub::TRS, 0, false);
    setConfig(3, hub::TRS, midifx::kAnyChannel, hub::TRS,
              midifx::kSameChannel, false);
    for (int r = 0; r < kRoutes; r++) {
      rebuild(r);
    }
  }

  const char *title() const override { return "MIDI FX"; }

  void update(const Keys &k) override {
    if (level_ == 0) {
      updateRoutes(k);
    } else if (level_ == 1) {
      updateRoute(k);
    } else {
      updateEffect(k);
    }
  }

  void draw() override {
    if (level_ == 0) {
      drawRoutes();
    } else if (level_ == 1) {
      drawRoute();
    } else {
      drawEffect();
    }
  }

private:
  // ------------------------------------------------------------- routes
  void setConfig(int r, uint8_t from, int8_t fromCh, uint8_t to,
                 int8_t toCh, bool on) {
    midifx::RouteConfig c;
    c.enabled = on;
    c.srcPort = from;
    c.srcChannel = fromCh;
    c.dstPort = to;
    c.dstChannel = toCh;
    hub::router().setRoute(r, c);
  }

  // Put the slots' effects into the router, in order, skipping empty ones.
  void rebuild(int r) {
    midifx::Router &router = hub::router();
    while (router.chainLength(r)) {
      router.removeEffect(r, router.chainLength(r) - 1);
    }
    for (int s = 0; s < kSlots; s++) {
      if (midifx::Effect *fx = slots[r][s].effect()) {
        router.addEffect(r, fx);
      }
    }
  }

  void updateRoutes(const Keys &k) {
    if (k.rep(KEY_UP)) {
      sel_ = (sel_ + kRoutes) % (kRoutes + 1);
    }
    if (k.rep(KEY_DOWN)) {
      sel_ = (sel_ + 1) % (kRoutes + 1);
    }
    if (k.hit(KEY_START)) {
      if (hub::clockSource() == hub::CLOCK_INTERNAL) {
        hub::running() ? hub::stopInternal() : hub::startInternal();
      }
    }
    if (sel_ == 0) {
      int d = k.rep(KEY_RIGHT) ? 1 : (k.rep(KEY_LEFT) ? -1 : 0);
      if (d) {
        hub::setBpm(hub::bpm() + d * (k.held & KEY_ALT ? 10 : 1));
      }
      if (k.hit(KEY_ENTER)) {
        hub::setClockSource(hub::clockSource() == hub::CLOCK_SEQTRAK
                                ? hub::CLOCK_INTERNAL
                                : hub::CLOCK_SEQTRAK);
      }
      if (k.hit(KEY_EDIT)) {
        hub::setClockOut(!hub::clockOut());
      }
      return;
    }
    int r = sel_ - 1;
    if (k.hit(KEY_ENTER)) {
      route_ = r;
      field_ = F_ON;
      setLevel(1);
    }
    if (k.hit(KEY_EDIT)) {
      midifx::RouteConfig c = hub::router().route(r);
      c.enabled = !c.enabled;
      hub::router().setRoute(r, c);
    }
  }

  void drawRoutes() {
    int y = ui::ROW_FIRST;
    bool internal = hub::clockSource() == hub::CLOCK_INTERNAL;
    char clock[32];
    if (internal) {
      snprintf(clock, sizeof(clock), "Clock: own %3u bpm %s%s", hub::bpm(),
               hub::running() ? "PLAY" : "stop",
               hub::clockOut() ? " >SEQ" : "");
    } else {
      snprintf(clock, sizeof(clock), "Clock: SEQTRAK      %s",
               hub::running() ? "PLAY" : "stop");
    }
    ui::row(y, sel_ == 0 ? ui::BG : ui::TEXT, sel_ == 0 ? ui::TEXT : ui::BG,
            " %s", clock);
    y += 2;
    for (int r = 0; r < kRoutes; r++) {
      const midifx::RouteConfig &c = hub::router().route(r);
      char from[4], to[4], fx[16] = "";
      if (c.srcChannel < 0) {
        snprintf(from, sizeof(from), "*");
      } else {
        snprintf(from, sizeof(from), "%d", c.srcChannel + 1);
      }
      if (c.dstChannel < 0) {
        snprintf(to, sizeof(to), "=");
      } else {
        snprintf(to, sizeof(to), "%d", c.dstChannel + 1);
      }
      for (int s = 0; s < kSlots; s++) {
        uint8_t t = slots[r][s].type;
        if (t != FX_NONE) {
          size_t n = strlen(fx);
          snprintf(fx + n, sizeof(fx) - n, "%s%s", n ? "+" : "", kFxShort[t]);
        }
      }
      bool s = sel_ == r + 1;
      chargfx_color_t fg = c.enabled ? ui::TEXT : ui::DIM;
      ui::row(y + r, s ? ui::BG : fg, s ? fg : ui::BG,
              "%d %-3s %s %-2s>%s %-2s %s", r + 1, c.enabled ? "ON" : "off",
              portName(c.srcPort), from, portName(c.dstPort), to,
              fx[0] ? fx : "thru");
    }
    y += kRoutes + 1;
    ui::row(y++, ui::DIM, ui::BG, " * any channel  = same channel");
    ui::row(y++, ui::DIM, ui::BG, " SEQ = SEQTRAK (USB)");
    ui::row(y++, ui::DIM, ui::BG, " %s", "");
    if (sel_ == 0) {
      ui::row(y, ui::DIM, ui::BG, " %s",
              internal ? "LEFT/RIGHT tempo  EDIT >SEQ on/off"
                       : "ENTER: own clock");
    } else {
      ui::row(y, ui::DIM, ui::BG, " %d notes sounding",
              hub::router().soundingNotes(sel_ - 1));
    }
    ui::footer(char_key_enter_s " edit  EDIT on/off  PLAY clock");
  }

  // -------------------------------------------------------------- route
  void updateRoute(const Keys &k) {
    if (k.hit(KEY_ALT)) {
      setLevel(0);
      return;
    }
    if (k.rep(KEY_UP)) {
      field_ = (field_ + F_COUNT - 1) % F_COUNT;
    }
    if (k.rep(KEY_DOWN)) {
      field_ = (field_ + 1) % F_COUNT;
    }
    if (field_ >= F_FX1 && k.hit(KEY_ENTER) &&
        slots[route_][field_ - F_FX1].effect()) {
      slot_ = field_ - F_FX1;
      param_ = 0;
      setLevel(2);
      return;
    }
    int d = k.rep(KEY_RIGHT) ? 1 : (k.rep(KEY_LEFT) ? -1 : 0);
    if (!d) {
      return;
    }
    if (field_ >= F_FX1) {
      Slot &s = slots[route_][field_ - F_FX1];
      s.type = (uint8_t)((s.type + FX_TYPES + d) % FX_TYPES);
      rebuild(route_);
      return;
    }
    midifx::RouteConfig c = hub::router().route(route_);
    switch (field_) {
    case F_ON:
      c.enabled = !c.enabled;
      break;
    case F_FROM:
      c.srcPort = c.srcPort == hub::USB ? hub::TRS : hub::USB;
      break;
    case F_FROM_CH:
      c.srcChannel = (int8_t)stepChannel(c.srcChannel, d);
      break;
    case F_TO:
      c.dstPort = c.dstPort == hub::USB ? hub::TRS : hub::USB;
      break;
    case F_TO_CH:
      c.dstChannel = (int8_t)stepChannel(c.dstChannel, d);
      break;
    }
    hub::router().setRoute(route_, c);
  }

  // -1 (any / same), 0..15
  static int stepChannel(int ch, int d) { return (ch + 1 + d + 17) % 17 - 1; }

  void drawRoute() {
    const midifx::RouteConfig &c = hub::router().route(route_);
    int y = ui::ROW_FIRST;
    ui::row(y, ui::ACCENT, ui::BG, " Route %d", route_ + 1);
    y += 2;
    for (int f = 0; f < F_COUNT; f++) {
      char value[24];
      if (f >= F_FX1) {
        const Slot &s = slots[route_][f - F_FX1];
        snprintf(value, sizeof(value), "%s", kFxNames[s.type]);
      } else {
        switch (f) {
        case F_ON:
          snprintf(value, sizeof(value), "%s", c.enabled ? "On" : "Off");
          break;
        case F_FROM:
          snprintf(value, sizeof(value), "%s",
                   c.srcPort == hub::USB ? "SEQTRAK (USB)" : "TRS MIDI in");
          break;
        case F_FROM_CH:
          channelText(c.srcChannel, "any", value, sizeof(value));
          break;
        case F_TO:
          snprintf(value, sizeof(value), "%s",
                   c.dstPort == hub::USB ? "SEQTRAK (USB)" : "TRS MIDI out");
          break;
        case F_TO_CH:
          channelText(c.dstChannel, "same", value, sizeof(value));
          break;
        }
      }
      char label[12];
      if (f >= F_FX1) {
        snprintf(label, sizeof(label), "Effect %d", f - F_FX1 + 1);
      } else {
        snprintf(label, sizeof(label), "%s", kFieldNames[f]);
      }
      bool s = f == field_;
      ui::row(y + f + (f >= F_FX1 ? 1 : 0), s ? ui::BG : ui::TEXT,
              s ? ui::TEXT : ui::BG, " %-9s %s", label, value);
    }
    ui::row(y + F_FX1, ui::FAINT, ui::BG, " %s", "effects, in order:");
    ui::footer(char_indicator_leftNoRight_s char_indicator_rightNoLeft_s
               " change  " char_key_enter_s " fx  ALT back");
  }

  // ------------------------------------------------------------- effect
  void updateEffect(const Keys &k) {
    midifx::Effect *fx = slots[route_][slot_].effect();
    if (k.hit(KEY_ALT) || !fx) {
      setLevel(1);
      return;
    }
    uint8_t n = fx->numParams();
    if (k.rep(KEY_UP)) {
      param_ = (uint8_t)((param_ + n - 1) % n);
    }
    if (k.rep(KEY_DOWN)) {
      param_ = (uint8_t)((param_ + 1) % n);
    }
    int d = k.rep(KEY_RIGHT) ? 1 : (k.rep(KEY_LEFT) ? -1 : 0);
    if (d) {
      fx->set(param_, (int16_t)(fx->get(param_) + d));
    }
  }

  void drawEffect() {
    midifx::Effect *fx = slots[route_][slot_].effect();
    int y = ui::ROW_FIRST;
    ui::row(y, ui::ACCENT, ui::BG, " Route %d, effect %d: %s", route_ + 1,
            slot_ + 1, fx ? fx->name() : "-");
    y += 2;
    if (!fx) {
      return;
    }
    for (uint8_t i = 0; i < fx->numParams(); i++) {
      char value[16];
      fx->format(i, value, sizeof(value));
      bool s = i == param_;
      ui::row(y + i, s ? ui::BG : ui::TEXT, s ? ui::TEXT : ui::BG,
              " %-10s %s", fx->paramInfo(i).name, value);
    }
    // Modulators: the values last sent, one per output, under the settings
    char sent[40] = "";
    if (midifx::Modulator *mod = slots[route_][slot_].modulator()) {
      int len = snprintf(sent, sizeof(sent), " sent");
      for (uint8_t o = 0; o < mod->get(midifx::Modulator::OUTS); o++) {
        int v = mod->lastSent(o);
        if (v < 0) {
          len += snprintf(sent + len, sizeof(sent) - len, "%s", "   -");
        } else {
          len += snprintf(sent + len, sizeof(sent) - len, "%4d", v);
        }
      }
    }
    for (int i = fx->numParams(); i <= midifx::Effect::kMaxParams; i++) {
      bool line = i == fx->numParams() + 1;
      ui::row(y + i, line ? ui::FAINT : ui::TEXT, ui::BG, "%s",
              line ? sent : "");
    }
    ui::footer(char_indicator_leftNoRight_s char_indicator_rightNoLeft_s
               " change  ALT back");
  }

  void setLevel(int l) {
    level_ = l;
    ui::clear(); // the levels use different rows
  }

  int level_ = 0; // 0 routes, 1 route, 2 effect
  int sel_ = 1;   // routes level: 0 clock, 1..4 routes
  int route_ = 0;
  int field_ = 0;
  int slot_ = 0;
  uint8_t param_ = 0;
};

FxPage instance;
} // namespace

Page &fxPage = instance;
