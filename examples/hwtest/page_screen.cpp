// Screen test: full-screen patterns drawn straight to the LCD.
//   LEFT/RIGHT (or UP/DOWN)  previous / next pattern
//   PLAY                     auto-cycle on/off (1.5 s per pattern)
#include "board/platform.h"
#include "pages.h"
#include "pt/ui.h"
#include <stdio.h>

using namespace pt;

namespace {

// Two palette slots are borrowed for arbitrary RGB565 colours and restored
// on exit.
const int SLOT_A = 15, SLOT_B = 14;
const uint16_t SLOT_A_DEFAULT = 0xB6FD, SLOT_B_DEFAULT = 0x351E;

const int PX_W = TEXT_WIDTH * CHAR_WIDTH;   // 320
const int PX_H = TEXT_HEIGHT * CHAR_HEIGHT; // 240

void rect(uint16_t rgb565, int x, int y, int w, int h, int slot = SLOT_A) {
  chargfx_set_palette_color(slot, rgb565);
  chargfx_fill_rect(slot, x, y, w, h);
}

uint16_t rgb(int r, int g, int b) { // 0..255 each
  return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

struct Pattern {
  const char *name;
  uint16_t color; // solid fills
  void (*draw)(); // or custom
};

void draw_gradients() {
  // Four bands: red, green, blue, grey; 32 steps each
  const int steps = 32, bw = PX_W / steps, bh = PX_H / 4;
  for (int i = 0; i < steps; i++) {
    int v = i * 255 / (steps - 1);
    rect(rgb(v, 0, 0), i * bw, 0, bw, bh);
    rect(rgb(0, v, 0), i * bw, bh, bw, bh);
    rect(rgb(0, 0, v), i * bw, 2 * bh, bw, bh);
    rect(rgb(v, v, v), i * bw, 3 * bh, bw, PX_H - 3 * bh);
  }
}

void draw_grid() {
  rect(0x0000, 0, 0, PX_W, PX_H);
  // 20 px grid
  chargfx_set_palette_color(SLOT_B, rgb(70, 70, 70));
  for (int x = 20; x < PX_W; x += 20) {
    chargfx_fill_rect(SLOT_B, x, 0, 1, PX_H);
  }
  for (int y = 20; y < PX_H; y += 20) {
    chargfx_fill_rect(SLOT_B, 0, y, PX_W, 1);
  }
  // 1 px white border on the outermost pixels: all four edges must show
  chargfx_set_palette_color(SLOT_A, 0xFFFF);
  chargfx_fill_rect(SLOT_A, 0, 0, PX_W, 1);
  chargfx_fill_rect(SLOT_A, 0, PX_H - 1, PX_W, 1);
  chargfx_fill_rect(SLOT_A, 0, 0, 1, PX_H);
  chargfx_fill_rect(SLOT_A, PX_W - 1, 0, 1, PX_H);
  // centre cross
  chargfx_fill_rect(SLOT_A, PX_W / 2 - 1, PX_H / 2 - 20, 2, 40);
  chargfx_fill_rect(SLOT_A, PX_W / 2 - 20, PX_H / 2 - 1, 40, 2);
  // corner markers: red top-left, green top-right, blue bottom-left
  rect(0xF800, 4, 4, 12, 12);
  rect(0x07E0, PX_W - 16, 4, 12, 12);
  rect(0x001F, 4, PX_H - 16, 12, 12);
}

void draw_checker() {
  const int s = 10;
  chargfx_set_palette_color(SLOT_A, 0xFFFF);
  chargfx_set_palette_color(SLOT_B, 0x0000);
  for (int y = 0; y < PX_H; y += s) {
    for (int x = 0; x < PX_W; x += s) {
      chargfx_fill_rect(((x + y) / s) & 1 ? SLOT_A : SLOT_B, x, y, s, s);
    }
  }
}

void draw_palette() {
  // The 16 UI palette colours as 4x4 tiles, using the text layer.
  // Put the borrowed slots back first so tiles 14/15 show their real colour.
  chargfx_set_palette_color(SLOT_A, SLOT_A_DEFAULT);
  chargfx_set_palette_color(SLOT_B, SLOT_B_DEFAULT);
  for (int i = 0; i < 16; i++) {
    int tx = (i % 4) * 8, ty = (i / 4) * 6;
    ui::fill(tx, ty, 8, 6, (chargfx_color_t)i);
    char n[4];
    snprintf(n, sizeof(n), "%d", i);
    ui::text(tx + 1, ty + 1, n, i == 0 ? ui::TEXT : ui::BG,
             (chargfx_color_t)i);
  }
  chargfx_draw_region(0, 0, TEXT_WIDTH, TEXT_HEIGHT);
}

const Pattern kPatterns[] = {
    {"Red", 0xF800, nullptr},         {"Green", 0x07E0, nullptr},
    {"Blue", 0x001F, nullptr},        {"White", 0xFFFF, nullptr},
    {"Black", 0x0000, nullptr},       {"Grey 50%", 0x8410, nullptr},
    {"Cyan", 0x07FF, nullptr},        {"Magenta", 0xF81F, nullptr},
    {"Yellow", 0xFFE0, nullptr},      {"Gradients", 0, draw_gradients},
    {"Grid + edges", 0, draw_grid},   {"Checkerboard", 0, draw_checker},
    {"UI palette", 0, draw_palette},
};
const int kNumPatterns = sizeof(kPatterns) / sizeof(kPatterns[0]);

const uint32_t kAutoMs = 1500;
const uint32_t kLabelMs = 1200;

class ScreenPage : public Page {
public:
  const char *title() const override { return "Screen"; }
  bool ownsDisplay() const override { return true; }

  void enter() override {
    idx_ = 0;
    auto_ = false;
    show();
  }

  void exit() override {
    chargfx_set_palette_color(SLOT_A, SLOT_A_DEFAULT);
    chargfx_set_palette_color(SLOT_B, SLOT_B_DEFAULT);
  }

  void update(const Keys &k) override {
    uint32_t now = millis();
    if (k.rep(KEY_RIGHT | KEY_DOWN)) {
      step(+1);
    } else if (k.rep(KEY_LEFT | KEY_UP)) {
      step(-1);
    } else if (k.hit(KEY_START)) {
      auto_ = !auto_;
      next_auto_ = now + kAutoMs;
      show();
    } else if (auto_ && (int32_t)(now - next_auto_) >= 0) {
      next_auto_ = now + kAutoMs;
      idx_ = (idx_ + 1) % kNumPatterns;
      paint();
    }
  }

  void draw() override {
    // Remove the label once it has been visible long enough
    if (label_until_ && (int32_t)(millis() - label_until_) >= 0) {
      label_until_ = 0;
      paint();
    }
  }

private:
  void step(int d) {
    auto_ = false;
    idx_ = (idx_ + d + kNumPatterns) % kNumPatterns;
    show();
  }

  void paint() {
    const Pattern &p = kPatterns[idx_];
    if (p.draw) {
      p.draw();
    } else {
      rect(p.color, 0, 0, PX_W, PX_H);
    }
  }

  // Paint, then overlay a label on the bottom row for a moment
  void show() {
    paint();
    char buf[ui::W + 1];
    snprintf(buf, sizeof(buf), " %d/%d %s%s", idx_ + 1, kNumPatterns,
             kPatterns[idx_].name, auto_ ? "  [AUTO]" : "");
    ui::row(ui::H - 1, ui::BG, ui::TEXT, "%s", buf);
    ui::row(ui::H - 2, ui::DIM, ui::BG,
            " " char_key_left_s char_key_right_s " pattern  PLAY auto  NAV+"
            char_key_left_s " back");
    chargfx_draw_region(0, ui::H - 2, ui::W, 2);
    label_until_ = millis() + kLabelMs;
    if (!label_until_) {
      label_until_ = 1;
    }
  }

  int idx_ = 0;
  bool auto_ = false;
  uint32_t next_auto_ = 0;
  uint32_t label_until_ = 0;
};

ScreenPage instance;
} // namespace

Page &screenPage = instance;
