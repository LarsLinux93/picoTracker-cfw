// Text-mode UI helpers on top of chargfx (32 x 24 cells, 10x10 px each).
//
// Pages redraw their whole content every frame; chargfx only sends cells that
// actually changed to the LCD, so this is cheap.
#pragma once
#include "chargfx.h"
#include "glyphs.h"
#include <stdint.h>

namespace pt {
namespace ui {

static const int W = TEXT_WIDTH;  // 32
static const int H = TEXT_HEIGHT; // 24

// Rows reserved by the frame
static const int ROW_HEADER = 0;
static const int ROW_FOOTER = H - 1;
static const int ROW_FIRST = 2;     // first content row
static const int ROW_LAST = H - 3;  // last content row

// Colour roles (chargfx palette indices)
static const chargfx_color_t BG = CHARGFX_BG;
static const chargfx_color_t TEXT = CHARGFX_WHITE;
static const chargfx_color_t DIM = CHARGFX_GRAY;
static const chargfx_color_t FAINT = CHARGFX_DARK_SLATE_GRAY;
static const chargfx_color_t ACCENT = CHARGFX_YELLOW;
static const chargfx_color_t OK = CHARGFX_YELLOW_GREEN;
static const chargfx_color_t WARN = CHARGFX_ORANGE;
static const chargfx_color_t BAD = CHARGFX_HILITE;
static const chargfx_color_t INFO = CHARGFX_GURU_TXT;

void clear();
// Push changed cells to the LCD.
void flush();

void text(int x, int y, const char *s, chargfx_color_t fg = TEXT,
          chargfx_color_t bg = BG);
void textf(int x, int y, chargfx_color_t fg, const char *fmt, ...)
    __attribute__((format(printf, 4, 5)));
// Fill the rest of row y from column x with blanks.
void clearToEnd(int x, int y, chargfx_color_t bg = BG);
// Whole row, padded with blanks to the right edge.
void row(int y, chargfx_color_t fg, chargfx_color_t bg, const char *fmt, ...)
    __attribute__((format(printf, 4, 5)));
void fill(int x, int y, int w, int h, chargfx_color_t bg);
void hline(int x, int y, int w, chargfx_color_t fg = FAINT);
void box(int x, int y, int w, int h, chargfx_color_t fg, chargfx_color_t bg);
// Horizontal bar: `cells` wide, `value` of `max` filled.
void bar(int x, int y, int cells, int value, int max, chargfx_color_t fg,
         chargfx_color_t empty = FAINT);

// Page frame: inverted title bar with a USB status flag on the right, and a
// key-hint line at the bottom.
void header(const char *title);
void footer(const char *hints);

} // namespace ui
} // namespace pt
