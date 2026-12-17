// Application shell: board bring-up and the main loop.
//
//   int main() {
//     pt::init();
//     // ... app-specific setup (audio, ...)
//     pt::run(homePage);
//   }
//
// Built in, for every app:
//   NAV+LEFT             back to the home page (held 1 s on longBack pages)
//   USB serial 'b'       reboot into the USB bootloader (firmware update)
//   USB serial 'r'       reboot
// Add pt::firmwareUpdatePage() to your menu so updates also work from the
// device itself.
#pragma once
#include "pt/page.h"
#include <stdint.h>

namespace pt {

struct AppConfig {
  uint8_t brightness = 220;    // LCD backlight 0..255
  bool serialCommands = true;  // 'b' / 'r' on the USB serial port
  // Throw away MIDI input on pages that don't set usesMidi(). Turn off when a
  // background task reads MIDI itself.
  bool discardUnusedMidi = true;
};

// Clocks, pins, debug UART, TRS MIDI input, LCD and USB.
// Call first thing in main().
void init(const AppConfig &config = AppConfig());

// Run the page loop. Never returns.
[[noreturn]] void run(Page &home);

// Page switching; takes effect at the start of the next loop pass.
void open(Page &page);
void back(); // to the home page

// Called on every loop pass, before the current page's update(). Use it for
// work that has to continue whatever page is open.
void setBackgroundTask(void (*task)());

} // namespace pt
