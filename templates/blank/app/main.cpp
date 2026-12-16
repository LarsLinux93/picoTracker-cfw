// Entry point: set up the board, then run the page loop from a menu.
#include "pages.h"
#include "pt/app.h"
#include "pt/menu.h"

int main() {
  pt::init();

  static const pt::MenuItem items[] = {
      {"Hello", "A first page", &helloPage},
      pt::MenuItem::separator(),
      // Keep this entry: it lets you install new firmware without BOOTSEL.
      {"Firmware update", "Reboot to USB bootloader (UF2)",
       &pt::firmwareUpdatePage()},
  };
  static pt::MenuPage menu("My App", "MAIN MENU", items,
                           sizeof(items) / sizeof(items[0]));
  pt::run(menu);
}
