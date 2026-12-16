#include "page.h"
#include "ui.h"
#include <stdio.h>

namespace {

struct Item {
  const char *label;
  const char *desc;
  Page *page; // nullptr = separator
};

class MenuPage : public Page {
public:
  const char *title() const override { return "picoTracker CFW"; }

  void update(const Keys &k) override {
    if (k.rep(KEY_UP)) {
      move(-1);
    }
    if (k.rep(KEY_DOWN)) {
      move(+1);
    }
    if (k.hit(KEY_ENTER) || k.hit(KEY_RIGHT)) {
      app::open(items()[sel_].page);
    }
  }

  void draw() override {
    const Item *it = items();
    int y = ui::ROW_FIRST;
    ui::text(1, y, "HARDWARE TESTS", ui::DIM);
    y += 2;
    for (int i = 0; i < count(); i++) {
      if (!it[i].page) {
        ui::hline(1, y, ui::W - 2);
        y += 2;
        continue;
      }
      bool s = i == sel_;
      char line[ui::W + 1];
      snprintf(line, sizeof(line), " %s %-24s", s ? char_indicator_position_s : " ",
               it[i].label);
      ui::text(1, y, line, s ? ui::BG : ui::TEXT, s ? ui::TEXT : ui::BG);
      y += 1;
    }
    ui::row(ui::ROW_LAST, ui::DIM, ui::BG, " %s", it[sel_].desc);
    ui::footer(char_key_up_s char_key_down_s " select  " char_key_enter_s
               " open  NAV+" char_key_left_s " back");
  }

private:
  static const Item *items() {
    static const Item list[] = {
        {"Screen", "Colour fills, gradients, grid", &screenPage},
        {"Buttons", "Live key state, hardware layout", &buttonsPage},
        {"Audio", "Test tone: pitch, volume, wave", &audioPage},
        {"MIDI USB", "USB-MIDI monitor and thru", &midiUsbPage},
        {"MIDI Serial", "TRS MIDI monitor and thru", &midiSerialPage},
        {"SD Card", "Card detection and info", &sdPage},
        {nullptr, nullptr, nullptr},
        {"Firmware update", "Reboot to USB bootloader (UF2)", &updatePage},
    };
    return list;
  }
  static int count() { return 8; }

  void move(int d) {
    do {
      sel_ = (sel_ + d + count()) % count();
    } while (!items()[sel_].page);
  }

  int sel_ = 0;
};

MenuPage instance;
} // namespace

Page &menuPage = instance;
