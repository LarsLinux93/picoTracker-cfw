// SEQTRAK app: the picoTracker as a companion for the Yamaha SEQTRAK, which
// hosts it over USB MIDI. Step 1 of the plan: a monitor page that answers
// the hardware questions (see README.md).
#include "pages.h"
#include "pt/app.h"
#include "pt/menu.h"

int main() {
  pt::init();

  static const pt::MenuItem items[] = {
      {"Monitor", "SEQTRAK MIDI monitor and tests", &monitorPage},
      {"Keys", "Key reference for the monitor", &keysPage},
      pt::MenuItem::separator(),
      {"Firmware update", "Reboot to USB bootloader (UF2)",
       &pt::firmwareUpdatePage()},
  };
  static pt::MenuPage menu("picoTracker SEQTRAK", "SEQTRAK", items,
                           sizeof(items) / sizeof(items[0]));
  pt::run(menu);
}
