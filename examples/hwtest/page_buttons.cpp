// Buttons test: keys drawn in their physical arrangement (same layout as
// upstream's InputTester), lit while held, green once tested.
//
//          [ UP  ] [PLAY ] [EDIT ]
//  [LEFT ] [DOWN ] [RIGHT] [ENTER]
//          [ ALT ] [ NAV ]
//
// Every key is part of the test, so going back needs NAV+LEFT held for 1 s.
#include "pages.h"
#include "pt/ui.h"
#include <stdio.h>
#include <string.h>

using namespace pt;

namespace {

struct Key {
  uint16_t bit;
  const char *glyph;
  const char *label;
  int col, row;
};

const Key kKeys[] = {
    {KEY_UP, char_key_up_s, "UP", 1, 0},
    {KEY_START, char_key_play_s, "PLAY", 2, 0},
    {KEY_EDIT, char_key_edit_s, "EDIT", 3, 0},
    {KEY_LEFT, char_key_left_s, "LEFT", 0, 1},
    {KEY_DOWN, char_key_down_s, "DOWN", 1, 1},
    {KEY_RIGHT, char_key_right_s, "RIGHT", 2, 1},
    {KEY_ENTER, char_key_enter_s, "ENTER", 3, 1},
    {KEY_ALT, char_key_alt_s, "ALT", 1, 2},
    {KEY_NAV, char_key_nav_s, "NAV", 2, 2},
};
const int kNumKeys = sizeof(kKeys) / sizeof(kKeys[0]);

// Key cap geometry, in cells
const int CAP_W = 7, CAP_H = 4, GAP_X = 1, GAP_Y = 0;
const int ORIGIN_X = 0, ORIGIN_Y = 3;

class ButtonsPage : public Page {
public:
  const char *title() const override { return "Buttons"; }
  bool longBack() const override { return true; }

  void enter() override {
    seen_ = 0;
    presses_ = 0;
  }

  void update(const Keys &k) override {
    held_ = k.held;
    seen_ |= k.held;
    presses_ += __builtin_popcount(k.pressed);
  }

  void draw() override {
    for (int i = 0; i < kNumKeys; i++) {
      drawCap(kKeys[i]);
    }

    int y = ORIGIN_Y + 3 * (CAP_H + GAP_Y) + 1;
    int n = __builtin_popcount(seen_);
    if (seen_ == KEY_ALL) {
      ui::row(y, ui::OK, ui::BG, " " char_indicator_position_s
                                 " All 9 keys work");
    } else {
      ui::row(y, ui::WARN, ui::BG, " Press every key: %d/9 tested", n);
    }

    char names[ui::W + 1] = "";
    for (int i = 0; i < kNumKeys; i++) {
      if (held_ & kKeys[i].bit) {
        if (names[0]) {
          strncat(names, "+", sizeof(names) - strlen(names) - 1);
        }
        strncat(names, kKeys[i].label, sizeof(names) - strlen(names) - 1);
      }
    }
    ui::row(y + 2, ui::TEXT, ui::BG, " Held:  %s", names[0] ? names : "-");
    ui::row(y + 3, ui::DIM, ui::BG, " Mask:  0x%03X   Presses: %lu", held_,
            (unsigned long)presses_);

    ui::footer(" Hold NAV+" char_key_left_s " 1s: back");
  }

private:
  void drawCap(const Key &k) {
    int x = ORIGIN_X + k.col * (CAP_W + GAP_X);
    int y = ORIGIN_Y + k.row * (CAP_H + GAP_Y);
    bool held = held_ & k.bit;
    bool seen = seen_ & k.bit;

    chargfx_color_t fg = held ? ui::BG : (seen ? ui::OK : ui::DIM);
    chargfx_color_t bg = held ? ui::TEXT : ui::BG;
    ui::box(x, y, CAP_W, CAP_H, held ? ui::TEXT : fg, bg);

    // glyph on the first inner row, name on the second, centred
    int inner = CAP_W - 2;
    ui::text(x + 1 + inner / 2, y + 1, k.glyph, fg, bg);
    int len = strlen(k.label);
    ui::text(x + 1 + (inner - len) / 2, y + 2, k.label, fg, bg);
  }

  uint16_t held_ = 0, seen_ = 0;
  uint32_t presses_ = 0;
};

ButtonsPage instance;
} // namespace

Page &buttonsPage = instance;
