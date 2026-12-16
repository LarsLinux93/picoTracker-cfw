// MIDI monitor for one port (USB or TRS serial).
//   PLAY   MIDI thru on/off: everything received is sent straight back out
//          of the same port (byte-exact, incl. SysEx and realtime)
//   ENTER  send a test note (C-4, note off on release)
//   EDIT   clear the log
// Clock and active-sensing are counted, not logged.
#include "board/platform.h"
#include "midi_uart.h"
#include "pages.h"
#include "pt/midi.h"
#include "pt/ui.h"
#include "usb_device.h"
#include <stdio.h>

using namespace pt;

namespace {

struct LogEntry {
  midi::Event event;
  bool out; // sent by us
};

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
    head_ = count_ = 0;
    rx_ = tx_ = clocks_ = sensing_ = 0;
    bpm_x10_ = 0;
    parser_.reset();
  }

  void exit() override { thru_ = false; }

  void update(const Keys &k) override {
    if (k.hit(KEY_START)) {
      thru_ = !thru_;
    }
    if (k.hit(KEY_EDIT)) {
      head_ = count_ = 0;
    }
    if (k.hit(KEY_ENTER)) {
      send(midi::noteOn(1, 60, 100));
    }
    if (k.released & KEY_ENTER) {
      send(midi::noteOff(1, 60));
    }

    if (usb_) {
      uint8_t p[4];
      while (usb_midi_read_packet(p)) {
        if (thru_) {
          usb_midi_write_packet(p);
        }
        for (int i = 0; i < midi::usbPacketLength(p[0]); i++) {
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

    // Clock rate, measured over 1 s windows (24 clocks per quarter note)
    uint32_t now = millis();
    if (now - window_start_ >= 1000) {
      uint32_t ticks = clocks_ - window_ticks_;
      bpm_x10_ = ticks * 25 * 1000 / (now - window_start_);
      window_start_ = now;
      window_ticks_ = clocks_;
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
        const LogEntry &e = log_[(head_ + i) % kLogSize];
        char hex[10], desc[20];
        midi::formatHex(e.event, hex, sizeof(hex));
        midi::describe(e.event, desc, sizeof(desc));
        ui::row(y + r, e.out ? ui::ACCENT : ui::TEXT, ui::BG, "%s %-8s  %s",
                e.out ? char_indicator_rightNoLeft_s
                      : char_indicator_leftNoRight_s,
                hex, desc);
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

  void push(const midi::Event &e, bool out) {
    LogEntry entry = {e, out};
    if (count_ < kLogSize) {
      log_[(head_ + count_++) % kLogSize] = entry;
    } else {
      log_[head_] = entry;
      head_ = (head_ + 1) % kLogSize;
    }
  }

  void send(const midi::Event &e) {
    if (usb_) {
      if (!usb_midi_write(e.bytes, e.len)) {
        return; // not connected
      }
    } else {
      midi_uart_write(e.bytes, e.len);
    }
    tx_++;
    push(e, true);
  }

  void feed(uint8_t b) {
    midi::Event e;
    if (!parser_.feed(b, e)) {
      return;
    }
    rx_++;
    if (e.isRealtime() && e.status() == 0xF8) {
      clocks_++;
    } else if (e.isRealtime() && e.status() == 0xFE) {
      sensing_++;
    } else {
      push(e, false);
    }
  }

  bool usb_;
  bool thru_ = false;
  midi::Parser parser_;
  LogEntry log_[kLogSize];
  int head_ = 0, count_ = 0;
  uint32_t rx_ = 0, tx_ = 0, clocks_ = 0, sensing_ = 0;
  uint32_t window_start_ = 0, window_ticks_ = 0, bpm_x10_ = 0;
};

MidiPage usbInstance(true);
MidiPage serialInstance(false);
} // namespace

Page &midiUsbPage = usbInstance;
Page &midiSerialPage = serialInstance;
