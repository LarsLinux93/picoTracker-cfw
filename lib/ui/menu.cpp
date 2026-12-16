#include "pt/menu.h"
#include "pt/app.h"
#include "pt/ui.h"
#include <stdio.h>

namespace pt {

MenuPage::MenuPage(const char *title, const char *heading,
                   const MenuItem *items, int count)
    : title_(title), heading_(heading), items_(items), count_(count) {
  // Start on the first selectable item
  while (sel_ < count_ - 1 && !items_[sel_].page) {
    sel_++;
  }
}

void MenuPage::update(const Keys &k) {
  if (k.rep(KEY_UP)) {
    move(-1);
  }
  if (k.rep(KEY_DOWN)) {
    move(+1);
  }
  if ((k.hit(KEY_ENTER) || k.hit(KEY_RIGHT)) && items_[sel_].page) {
    open(*items_[sel_].page);
  }
}

void MenuPage::draw() {
  int y = ui::ROW_FIRST;
  if (heading_) {
    ui::text(1, y, heading_, ui::DIM);
    y += 2;
  }
  for (int i = 0; i < count_ && y < ui::ROW_LAST; i++) {
    if (!items_[i].page) {
      ui::hline(1, y, ui::W - 2);
      y += 2;
      continue;
    }
    bool s = i == sel_;
    char line[ui::W + 1];
    snprintf(line, sizeof(line), " %s %-24s",
             s ? char_indicator_position_s : " ", items_[i].label);
    ui::text(1, y, line, s ? ui::BG : ui::TEXT, s ? ui::TEXT : ui::BG);
    y += 1;
  }
  const char *desc = items_[sel_].description;
  ui::row(ui::ROW_LAST, ui::DIM, ui::BG, " %s", desc ? desc : "");
  ui::footer(char_key_up_s char_key_down_s " select  " char_key_enter_s
             " open  NAV+" char_key_left_s " back");
}

void MenuPage::move(int d) {
  for (int tries = 0; tries < count_; tries++) {
    sel_ = (sel_ + d + count_) % count_;
    if (items_[sel_].page) {
      return;
    }
  }
}

} // namespace pt
