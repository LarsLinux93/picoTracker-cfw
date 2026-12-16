// Firmware update: reboot into the RP2040 USB bootloader, no BOOTSEL needed.
#include "board/platform.h"
#include "pt/menu.h"
#include "pt/ui.h"
#include <stdio.h>

namespace pt {
namespace {

class UpdatePage : public Page {
public:
  const char *title() const override { return "Firmware update"; }

  void update(const Keys &k) override {
    if (k.hit(KEY_ENTER)) {
      reboot();
    }
  }

  void draw() override {
    int y = ui::ROW_FIRST + 1;
    ui::row(y++, ui::TEXT, ui::BG, " Restart into the USB bootloader");
    ui::row(y++, ui::TEXT, ui::BG, " to install new firmware.");
    y++;
    ui::row(y++, ui::DIM, ui::BG, " Then copy a .uf2 file to the");
    ui::row(y++, ui::DIM, ui::BG, " RPI-RP2 drive, or run:");
    ui::row(y++, ui::INFO, ui::BG, "   picotool load -x <file>.uf2");
    y += 2;
    ui::box(4, y, 24, 3, ui::ACCENT, ui::BG);
    ui::text(6, y + 1, char_key_enter_s " ENTER to restart", ui::ACCENT);
    ui::footer(" NAV+" char_key_left_s " cancel");
  }

private:
  void reboot() {
    ui::clear();
    ui::header("UPDATE MODE");
    int y = ui::ROW_FIRST + 2;
    ui::row(y++, ui::BG, ui::ACCENT, " Waiting for firmware...");
    y++;
    ui::row(y++, ui::TEXT, ui::BG, " Copy a .uf2 file to the");
    ui::row(y++, ui::TEXT, ui::BG, " RPI-RP2 drive.");
    y++;
    ui::row(y++, ui::DIM, ui::BG, " The device restarts when done.");
    ui::row(y++, ui::DIM, ui::BG, " Unplug USB to cancel.");
    ui::flush();
    printf("Rebooting into USB bootloader\n");
    sleep_ms(100);
    // The bootrom leaves the LCD alone, so this text stays on screen.
    platform_bootloader();
  }
};

} // namespace

Page &firmwareUpdatePage() {
  static UpdatePage instance;
  return instance;
}

} // namespace pt
