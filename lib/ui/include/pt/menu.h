// Generic vertical menu page.
//
//   static const pt::MenuItem items[] = {
//       {"Synth", "Play the synth", &synthPage},
//       pt::MenuItem::separator(),
//       {"Firmware update", "Reboot to USB bootloader", &pt::firmwareUpdatePage()},
//   };
//   static pt::MenuPage menu("My App", "MAIN MENU", items, 3);
//
// UP/DOWN select (with auto-repeat), ENTER or RIGHT opens the item's page.
#pragma once
#include "pt/page.h"

namespace pt {

struct MenuItem {
  const char *label;
  const char *description; // shown at the bottom for the selected item
  Page *page;              // nullptr: separator line

  static MenuItem separator() { return {nullptr, nullptr, nullptr}; }
};

class MenuPage : public Page {
public:
  // items must stay valid (static storage) for the menu's lifetime.
  MenuPage(const char *title, const char *heading, const MenuItem *items,
           int count);

  const char *title() const override { return title_; }
  void update(const Keys &keys) override;
  void draw() override;

private:
  void move(int d);

  const char *title_;
  const char *heading_;
  const MenuItem *items_;
  int count_;
  int sel_ = 0;
};

// Built-in page: confirm, then reboot into the RP2040 USB bootloader so a
// new .uf2 can be installed without pressing BOOTSEL.
Page &firmwareUpdatePage();

} // namespace pt
