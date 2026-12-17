// Key reference for the SEQTRAK monitor.
#include "pages.h"
#include "pt/ui.h"

using namespace pt;

namespace {

struct Line {
  const char *keys;
  const char *what;
};

const Line kLines[] = {
    {"UP/DOWN", "select track"},
    {"LEFT/RIGHT", "pattern -/+ (SysEx)"},
    {"ENTER", "hold: note C-4 on track"},
    {"ALT+ENTER", "mute on/off (CC23)"},
    {"EDIT", "read sound name"},
    {"ALT+EDIT", "read all 11 names"},
    {"PLAY", "send START + clock"},
    {"", "120 bpm; again: STOP"},
    {"ALT+LEFT", "read pattern/mute/solo"},
    {"ALT+UP", "identity request"},
    {"ALT+DOWN", "turn on USB SysEx"},
    {"", "transmit on SEQTRAK"},
    {"NAV+LEFT", "back to the menu"},
};

class KeysPage : public Page {
public:
  const char *title() const override { return "Monitor keys"; }
  void draw() override {
    int y = ui::ROW_FIRST;
    for (const Line &l : kLines) {
      ui::textf(1, y, ui::ACCENT, "%-11s", l.keys);
      ui::textf(12, y, ui::TEXT, "%-19s", l.what);
      y++;
    }
    y++;
    ui::text(1, y++, "Track rows: notes in, last", ui::DIM);
    ui::text(1, y++, "note, pattern (P), mute (M),", ui::DIM);
    ui::text(1, y++, "sound name.", ui::DIM);
    ui::footer(" NAV+LEFT back");
  }
};

KeysPage instance;
} // namespace

Page &keysPage = instance;
