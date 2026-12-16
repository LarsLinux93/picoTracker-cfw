#include "pt/ui.h"
#include "usb_device.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace pt {
namespace ui {

void clear() {
  chargfx_clear(BG);
  // chargfx_clear() already drew everything; drop stale dirty flags.
  chargfx_draw_changed();
}

void flush() { chargfx_draw_changed(); }

void text(int x, int y, const char *s, chargfx_color_t fg,
          chargfx_color_t bg) {
  if (y < 0 || y >= H) {
    return;
  }
  chargfx_set_foreground(fg);
  chargfx_set_background(bg);
  chargfx_set_cursor(x, y);
  chargfx_print(s, false);
}

void textf(int x, int y, chargfx_color_t fg, const char *fmt, ...) {
  char buf[W + 1];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  text(x, y, buf, fg, BG);
}

void clearToEnd(int x, int y, chargfx_color_t bg) {
  fill(x, y, W - x, 1, bg);
}

void row(int y, chargfx_color_t fg, chargfx_color_t bg, const char *fmt,
         ...) {
  char buf[W + 1];
  va_list ap;
  va_start(ap, fmt);
  int n = vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  if (n < 0) {
    n = 0;
  }
  if (n > W) {
    n = W;
  }
  memset(buf + n, ' ', W - n);
  buf[W] = 0;
  text(0, y, buf, fg, bg);
}

void fill(int x, int y, int w, int h, chargfx_color_t bg) {
  char line[W + 1];
  if (w <= 0) {
    return;
  }
  if (w > W) {
    w = W;
  }
  memset(line, ' ', w);
  line[w] = 0;
  for (int i = 0; i < h; i++) {
    text(x, y + i, line, TEXT, bg);
  }
}

void hline(int x, int y, int w, chargfx_color_t fg) {
  char line[W + 1];
  if (w > W) {
    w = W;
  }
  memset(line, GLYPH(char_border_single_horizontal_s), w);
  line[w] = 0;
  text(x, y, line, fg, BG);
}

void box(int x, int y, int w, int h, chargfx_color_t fg, chargfx_color_t bg) {
  char line[W + 1];
  if (w < 2 || h < 2 || w > W) {
    return;
  }
  // top
  memset(line, GLYPH(char_border_single_horizontal_s), w);
  line[0] = GLYPH(char_border_single_topLeft_s);
  line[w - 1] = GLYPH(char_border_single_topRight_s);
  line[w] = 0;
  text(x, y, line, fg, bg);
  // sides
  memset(line, ' ', w);
  line[0] = line[w - 1] = GLYPH(char_border_single_vertical_s);
  for (int i = 1; i < h - 1; i++) {
    text(x, y + i, line, fg, bg);
  }
  // bottom
  memset(line, GLYPH(char_border_single_horizontal_s), w);
  line[0] = GLYPH(char_border_single_bottomLeft_s);
  line[w - 1] = GLYPH(char_border_single_bottomRight_s);
  text(x, y + h - 1, line, fg, bg);
}

void bar(int x, int y, int cells, int value, int max, chargfx_color_t fg,
         chargfx_color_t empty) {
  int filled = max > 0 ? (value * cells + max / 2) / max : 0;
  for (int i = 0; i < cells; i++) {
    text(x + i, y, i < filled ? char_block_full_s : char_block_light_s,
         i < filled ? fg : empty, BG);
  }
}

void header(const char *title) {
  // Built in one buffer so unchanged cells are not rewritten every frame.
  char buf[W + 1];
  snprintf(buf, sizeof(buf), " %-25.25s%s", title,
           usb_device_mounted() ? " USB  " : "      ");
  text(0, ROW_HEADER, buf, BG, ACCENT);
}

void footer(const char *hints) {
  hline(0, ROW_FOOTER - 1, W);
  row(ROW_FOOTER, DIM, BG, "%s", hints);
}

} // namespace ui
} // namespace pt
