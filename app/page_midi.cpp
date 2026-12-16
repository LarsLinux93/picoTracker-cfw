// MIDI monitor for one port (USB or TRS serial).
//   PLAY   MIDI thru on/off: everything received is sent straight back out
//          of the same port (byte-exact, incl. SysEx and realtime)
//   ENTER  send a test note (C-4, note off on release)
//   EDIT   clear the log
// Clock and active-sensing are counted, not logged.
#include "board/platform.h"
#include "midi_uart.h"
#include "page.h"
#include "ui.h"
#include "usb_device.h"
#include <stdio.h>
#include <string.h>

namespace {

// --- Byte-stream parser: assembles complete messages -----------------------
struct Parser {
  uint8_t status = 0;     // running status (channel / system common)
  uint8_t data[2];
  uint8_t have = 0, need = 0;
  bool in_sysex = false;
  uint32_t sysex_len = 0;

  static uint8_t dataBytes(uint8_t st) {
    switch (st & 0xF0) {
    case 0xC0:
    case 0xD0:
      return 1;
    case 0xF0:
      return st == 0xF2 ? 2 : (st == 0xF1 || st == 0xF3) ? 1 : 0;
    default:
      return 2;
    }
  }
};

enum EventKind { EV_MSG, EV_SYSEX };
struct Event {
  EventKind kind;
  uint8_t bytes[3];
  uint8_t len;
  uint32_t sysex_len;
  bool out; // sent by us
};

// --- Message formatting ----------------------------------------------------
void format_event(const Event &e, char *out, size_t sz) {
  const char *dir = e.out ? char_indicator_rightNoLeft_s
                          : char_indicator_leftNoRight_s;
  if (e.kind == EV_SYSEX) {
    snprintf(out, sz, "%s F0..F7    SysEx %lu bytes", dir,
             (unsigned long)e.sysex_len);
    return;
  }
  char hex[10];
  if (e.len == 1) {
    snprintf(hex, sizeof(hex), "%02X", e.bytes[0]);
  } else if (e.len == 2) {
    snprintf(hex, sizeof(hex), "%02X %02X", e.bytes[0], e.bytes[1]);
  } else {
    snprintf(hex, sizeof(hex), "%02X %02X %02X", e.bytes[0], e.bytes[1],
             e.bytes[2]);
  }

  uint8_t st = e.bytes[0], d1 = e.bytes[1], d2 = e.bytes[2];
  int ch = (st & 0x0F) + 1;
  char desc[20];
  static const char *notes[] = {"C-", "C#", "D-", "D#", "E-", "F-",
                                "F#", "G-", "G#", "A-", "A#", "B-"};
  switch (st & 0xF0) {
  case 0x80:
  case 0x90:
    snprintf(desc, sizeof(desc), "%s%2d %s%d %3d",
             ((st & 0xF0) == 0x90 && d2) ? "NoteOn " : "NoteOff", ch,
             notes[d1 % 12], d1 / 12 - 1, d2);
    break;
  case 0xA0:
    snprintf(desc, sizeof(desc), "PolyAT %2d %3d %3d", ch, d1, d2);
    break;
  case 0xB0:
    snprintf(desc, sizeof(desc), "CC     %2d %3d=%3d", ch, d1, d2);
    break;
  case 0xC0:
    snprintf(desc, sizeof(desc), "Prog   %2d %3d", ch, d1);
    break;
  case 0xD0:
    snprintf(desc, sizeof(desc), "ChanAT %2d %3d", ch, d1);
    break;
  case 0xE0:
    snprintf(desc, sizeof(desc), "Bend   %2d %+5d", ch,
             (int)((d2 << 7) | d1) - 8192);
    break;
  default:
    switch (st) {
    case 0xF1: snprintf(desc, sizeof(desc), "MTC qframe"); break;
    case 0xF2: snprintf(desc, sizeof(desc), "SongPos %d", (d2 << 7) | d1); break;
    case 0xF3: snprintf(desc, sizeof(desc), "SongSel %d", d1); break;
    case 0xF6: snprintf(desc, sizeof(desc), "TuneReq"); break;
    case 0xFA: snprintf(desc, sizeof(desc), "Start"); break;
    case 0xFB: snprintf(desc, sizeof(desc), "Continue"); break;
    case 0xFC: snprintf(desc, sizeof(desc), "Stop"); break;
    case 0xFF: snprintf(desc, sizeof(desc), "Reset"); break;
    default: snprintf(desc, sizeof(desc), "?"); break;
    }
  }
  snprintf(out, sz, "%s %-8s  %s", dir, hex, desc);
}

// --- Page --------------------------------------------------------------------
class MidiPage : public Page {
public:
  explicit MidiPage(bool usb) : usb_(usb) {}

  const char *title() const override {
    return usb_ ? "MIDI USB" : "MIDI Serial (TRS)";
  }
  bool usesMidi() const override { return true; }

  void enter() override {
    // Throw away anything that arrived while the page was closed
    uint8_t b, p[4];
    while (usb_ ? usb_midi_read_packet(p) : midi_uart_read_byte(&b)) {
    }
    clearLog();
    rx_ = tx_ = clocks_ = sensing_ = 0;
    parser_ = Parser();
  }

  void exit() override { thru_ = false; }

  void update(const Keys &k) override {
    if (k.hit(KEY_START)) {
      thru_ = !thru_;
    }
    if (k.hit(KEY_EDIT)) {
      clearLog();
    }
    static const uint8_t on[3] = {0x90, 60, 100}, off[3] = {0x80, 60, 0};
    if (k.hit(KEY_ENTER)) {
      send(on);
    }
    if (k.released & KEY_ENTER) {
      send(off);
    }

    if (usb_) {
      uint8_t p[4];
      while (usb_midi_read_packet(p)) {
        if (thru_) {
          usb_midi_write_packet(p);
        }
        // CIN -> number of MIDI bytes in the packet
        static const uint8_t len[16] = {0, 0, 2, 3, 3, 1, 2, 3,
                                        3, 3, 3, 3, 2, 2, 3, 1};
        for (int i = 0; i < len[p[0] & 0x0F]; i++) {
          feed(p[1 + i]);
        }
      }
    } else {
      uint8_t b;
      while (midi_uart_read_byte(&b)) {
        if (thru_) {
          midi_uart_write(&b, 1);
        }
        feed(b);
      }
    }

    // Clock rate, measured over 1 s windows
    uint32_t now = millis();
    if (now - clock_window_start_ >= 1000) {
      uint32_t ticks = clocks_ - clock_window_ticks_;
      bpm_x10_ = ticks * 600 / 24 * 1000 / (now - clock_window_start_);
      clock_window_start_ = now;
      clock_window_ticks_ = clocks_;
    }
  }

  void draw() override {
    int y = ui::ROW_FIRST;
    if (usb_) {
      bool up = usb_device_mounted();
      ui::textf(1, y, up ? ui::OK : ui::WARN, "%-15s",
                up ? "USB connected" : "USB not connected");
    } else {
      ui::textf(1, y, ui::TEXT, "%-15s", "UART0 31250 bd");
    }
    ui::text(19, y, thru_ ? " THRU ON  " : " THRU OFF ", ui::BG,
             thru_ ? ui::OK : ui::DIM);
    y++;
    if (bpm_x10_) {
      ui::textf(1, y, ui::DIM, "in %-5lu out %-5lu clk %3lu.%lu  ",
                (unsigned long)rx_, (unsigned long)tx_,
                (unsigned long)(bpm_x10_ / 10), (unsigned long)(bpm_x10_ % 10));
    } else {
      ui::textf(1, y, ui::DIM, "in %-5lu out %-5lu %s       ",
                (unsigned long)rx_, (unsigned long)tx_,
                sensing_ ? "act.sense" : "         ");
    }
    y++;
    ui::hline(0, y, ui::W);
    y++;

    // Log, oldest at the top
    int rows = ui::ROW_LAST - y + 1;
    int first = count_ > rows ? count_ - rows : 0;
    for (int r = 0; r < rows; r++) {
      int i = first + r;
      if (i < count_) {
        const Event &e = log_[(head_ + i) % kLogSize];
        char line[ui::W + 1];
        format_event(e, line, sizeof(line));
        ui::row(y + r, e.out ? ui::ACCENT : ui::TEXT, ui::BG, "%s", line);
      } else if (r == 0 && count_ == 0) {
        ui::row(y + r, ui::FAINT, ui::BG, " waiting for MIDI...");
      } else {
        ui::row(y + r, ui::TEXT, ui::BG, "%s", "");
      }
    }

    ui::footer(" PLAY thru  " char_key_enter_s " note  EDIT clear");
  }

private:
  static const int kLogSize = 32;

  void clearLog() { head_ = count_ = 0; }

  void push(const Event &e) {
    if (count_ < kLogSize) {
      log_[(head_ + count_++) % kLogSize] = e;
    } else {
      log_[head_] = e;
      head_ = (head_ + 1) % kLogSize;
    }
  }

  void send(const uint8_t msg[3]) {
    if (usb_) {
      if (!usb_midi_write(msg, 3)) {
        return;
      }
    } else {
      midi_uart_write(msg, 3);
    }
    tx_++;
    Event e = {EV_MSG, {msg[0], msg[1], msg[2]}, 3, 0, true};
    push(e);
  }

  void feed(uint8_t b) {
    Parser &p = parser_;
    if (b >= 0xF8) { // realtime: may appear anywhere, even inside SysEx
      rx_++;
      if (b == 0xF8) {
        clocks_++;
      } else if (b == 0xFE) {
        sensing_++;
      } else {
        Event e = {EV_MSG, {b, 0, 0}, 1, 0, false};
        push(e);
      }
      return;
    }
    if (b == 0xF0) {
      p.in_sysex = true;
      p.sysex_len = 1;
      p.status = 0;
      return;
    }
    if (p.in_sysex) {
      p.sysex_len++;
      if (b == 0xF7 || (b & 0x80)) { // F7, or an unterminated SysEx
        rx_++;
        Event e = {EV_SYSEX, {0, 0, 0}, 0, p.sysex_len, false};
        push(e);
        p.in_sysex = false;
        if (b == 0xF7) {
          return;
        }
      } else {
        return;
      }
    }
    if (b & 0x80) {
      p.status = b;
      p.have = 0;
      p.need = Parser::dataBytes(b);
      if (p.need == 0) { // tune request etc.
        rx_++;
        Event e = {EV_MSG, {b, 0, 0}, 1, 0, false};
        push(e);
        if (b >= 0xF0) {
          p.status = 0;
        }
      }
      return;
    }
    if (!p.status) {
      return; // stray data byte
    }
    p.data[p.have++] = b;
    if (p.have == p.need) {
      rx_++;
      Event e = {EV_MSG, {p.status, p.data[0], p.need > 1 ? p.data[1] : (uint8_t)0},
                 (uint8_t)(1 + p.need), 0, false};
      push(e);
      p.have = 0;
      if (p.status >= 0xF0) {
        p.status = 0; // no running status for system common
      }
    }
  }

  bool usb_;
  bool thru_ = false;
  Parser parser_;
  Event log_[kLogSize];
  int head_ = 0, count_ = 0;
  uint32_t rx_ = 0, tx_ = 0, clocks_ = 0, sensing_ = 0;
  uint32_t clock_window_start_ = 0, clock_window_ticks_ = 0, bpm_x10_ = 0;
};

MidiPage usbInstance(true);
MidiPage serialInstance(false);
} // namespace

Page &midiUsbPage = usbInstance;
Page &midiSerialPage = serialInstance;
