// A full-screen page. The main loop calls update() every pass (input and
// I/O) and draw() at ~30 Hz, then flushes changed cells to the LCD.
#pragma once
#include "keys.h"

class Page {
public:
  virtual ~Page() {}
  virtual const char *title() const = 0;
  virtual void enter() {}
  virtual void exit() {}
  virtual void update(const Keys &keys) { (void)keys; }
  virtual void draw() = 0;

  // Back to the menu is NAV+LEFT. Pages that test every key (buttons)
  // require the combo to be held instead of just pressed.
  virtual bool longBack() const { return false; }
  // Page drives the LCD directly (screen test): no frame, no auto-flush.
  virtual bool ownsDisplay() const { return false; }
  // Page reads MIDI itself; otherwise the main loop discards MIDI input.
  virtual bool usesMidi() const { return false; }
};

namespace app {
void open(Page *page); // switch page (clears the screen, calls enter())
void back();           // return to the menu
} // namespace app

// Page instances (one file each)
extern Page &menuPage;
extern Page &screenPage;
extern Page &buttonsPage;
extern Page &audioPage;
extern Page &midiUsbPage;
extern Page &midiSerialPage;
extern Page &sdPage;
extern Page &updatePage;
