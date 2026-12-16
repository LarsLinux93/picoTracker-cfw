// A full-screen page. The app loop (pt::run) calls update() every pass for
// input and I/O, and draw() at ~30 Hz, then sends changed cells to the LCD.
#pragma once
#include "pt/keys.h"

namespace pt {

class Page {
public:
  virtual ~Page() {}
  // Shown in the title bar
  virtual const char *title() const = 0;
  // Called after the screen was cleared on opening the page
  virtual void enter() {}
  // Called before switching to another page
  virtual void exit() {}
  virtual void update(const Keys &keys) { (void)keys; }
  virtual void draw() = 0;

  // NAV+LEFT goes back to the home page. Pages that need every key for
  // themselves (e.g. a button test) can require the combo to be held 1 s.
  virtual bool longBack() const { return false; }
  // The page drives the LCD directly (e.g. full-screen graphics): no title
  // bar and no automatic flush of the text layer.
  virtual bool ownsDisplay() const { return false; }
  // The page reads MIDI input itself. Otherwise the app loop discards
  // incoming MIDI so the USB and UART buffers don't fill up.
  virtual bool usesMidi() const { return false; }
};

} // namespace pt
