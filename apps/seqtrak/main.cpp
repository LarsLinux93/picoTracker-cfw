// SEQTRAK app: the picoTracker as a companion for the Yamaha SEQTRAK, which
// hosts it over USB MIDI. See README.md.
//
// Copyright 2026 the picoTracker SEQTRAK firmware authors.
// SPDX-License-Identifier: GPL-3.0-or-later
// (it links lib/midifx, which is GPL-3.0-or-later)
#include "midi_hub.h"
#include "pages.h"
#include "pt/app.h"
#include "pt/menu.h"
#include "song_state.h"

int main() {
  pt::AppConfig config;
  config.discardUnusedMidi = false; // the hub reads MIDI on every page
  pt::init(config);
  hub::init();
  songs::init();
  pt::setBackgroundTask(hub::task);

  static const pt::MenuItem items[] = {
      {"Monitor", "SEQTRAK MIDI monitor and tests", &monitorPage},
      {"Keys", "Key reference for the monitor", &keysPage},
      {"MIDI FX", "Router, effects, modulators, generators", &fxPage},
      {"Song", "Capture scenes, chain them, fades", &songPage},
      {"Sound", "Read a track's sound, list all values", &soundPage},
      pt::MenuItem::separator(),
      {"Firmware update", "Reboot to USB bootloader (UF2)",
       &pt::firmwareUpdatePage()},
  };
  static pt::MenuPage menu("picoTracker SEQTRAK", "SEQTRAK", items,
                           sizeof(items) / sizeof(items[0]));
  pt::run(menu);
}
