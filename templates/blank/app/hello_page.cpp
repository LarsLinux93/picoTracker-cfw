// A page: update() handles keys and I/O every loop pass, draw() redraws the
// content ~30 times per second (only changed characters reach the LCD).
#include "pages.h"
#include "pt/ui.h"

using namespace pt;

namespace {

class HelloPage : public Page {
public:
  const char *title() const override { return "Hello"; }

  void enter() override { count_ = 0; }

  void update(const Keys &keys) override {
    if (keys.rep(KEY_UP)) {
      count_++;
    }
    if (keys.rep(KEY_DOWN)) {
      count_--;
    }
  }

  void draw() override {
    ui::row(ui::ROW_FIRST + 1, ui::ACCENT, ui::BG, " Hello, picoTracker!");
    ui::row(ui::ROW_FIRST + 3, ui::TEXT, ui::BG, " Counter: %d", count_);
    ui::footer(" " char_key_up_s char_key_down_s " count  NAV+" char_key_left_s
               " back");
  }

private:
  int count_ = 0;
};

HelloPage instance;
} // namespace

Page &helloPage = instance;
