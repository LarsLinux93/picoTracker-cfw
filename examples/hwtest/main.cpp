// picoTracker hardware test: a menu of test pages for the screen, buttons,
// audio, USB and TRS MIDI, and the SD card. Example app for the platform.
#include "audio_engine.h"
#include "pages.h"
#include "pt/app.h"
#include "pt/menu.h"

int main() {
  pt::init();
  audio_engine_init(); // the I2S tone generator used by the Audio page

  static const pt::MenuItem items[] = {
      {"Screen", "Colour fills, gradients, grid", &screenPage},
      {"Buttons", "Live key state, hardware layout", &buttonsPage},
      {"Audio", "Test tone: pitch, volume, wave", &audioPage},
      {"MIDI USB", "USB-MIDI monitor and thru", &midiUsbPage},
      {"MIDI Serial", "TRS MIDI monitor and thru", &midiSerialPage},
      {"SD Card", "Card detection and info", &sdPage},
      pt::MenuItem::separator(),
      {"Firmware update", "Reboot to USB bootloader (UF2)",
       &pt::firmwareUpdatePage()},
  };
  static pt::MenuPage menu("picoTracker CFW", "HARDWARE TESTS", items,
                           sizeof(items) / sizeof(items[0]));
  pt::run(menu);
}
