// SEQTRAK monitor: a test bench for the questions in the firmware plan
// (H1-H6). It shows what the SEQTRAK sends over USB and has a few test
// actions. Keys are listed on the Keys page (help_page.cpp).
//
// Screen:
//   row 2   identity / SysEx status
//   row 3   transport: who sends the clock, tempo, bar.beat.step
//   5-15    the 11 tracks: notes received, last note, pattern we selected,
//           M = muted, S = the solo track, sound name read from the SEQTRAK
//   17-21   log of everything else (CC, PC, SysEx, our own messages, TRS in)
#include "board/platform.h"
#include "midi_hub.h"
#include "pages.h"
#include "pico/time.h"
#include "pt/midi.h"
#include "pt/ui.h"
#include "seqtrak/sysex.h"
#include "usb_device.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

using namespace pt;

namespace {

const char *const kTrackNames[seqtrak::NUM_TRACKS] = {
    "KICK", "SNARE", "CLAP", "HAT 1", "HAT 2", "PERC 1",
    "PERC 2", "SYNTH 1", "SYNTH 2", "DX", "SAMPLER"};

const int kRowStatus = ui::ROW_FIRST;      // 2
const int kRowTransport = ui::ROW_FIRST + 1;
const int kRowTracks = ui::ROW_FIRST + 3;  // 5..15
const int kRowLog = kRowTracks + seqtrak::NUM_TRACKS + 1; // 17..21
const int kLogRows = ui::ROW_LAST - kRowLog + 1;

const uint32_t kNameTimeoutMs = 1500;
const int64_t kClockPeriodUs = 20833; // 24 per quarter note at 120 BPM

volatile uint32_t clockTicksDue = 0; // set by the timer, sent by update()

bool clockTimerCallback(repeating_timer_t *) {
  clockTicksDue++;
  return true;
}

struct Track {
  uint32_t notes = 0;  // note-ons received
  int lastNote = -1;
  uint32_t lastAt = 0; // millis() of the last note-on
  int pattern = -1;    // pattern we selected (0..5), -1 = not sent yet
  bool muted = false;  // last mute CC we sent
  char sound[24] = "";
};

struct LogLine {
  char text[ui::W + 1];
  chargfx_color_t colour;
};

class MonitorPage : public Page {
public:
  const char *title() const override { return "SEQTRAK monitor"; }
  bool longBack() const override { return false; }

  void enter() override {
    usbParser_.reset();
    trsParser_.reset();
    hub::setListener(onByte); // the hub reads the ports and shows us bytes
  }

  void exit() override {
    hub::setListener(nullptr);
    stopClock();
  }

  static void onByte(uint8_t port, uint8_t b);

  void update(const Keys &k) override {
    uint32_t now = millis();
    bool alt = k.held & KEY_ALT;

    // Ask who is there once the SEQTRAK has mounted us
    bool mounted = usb_device_mounted();
    if (mounted && !wasMounted_) {
      askedIdentityAt_ = now + 500; // give the host a moment
    }
    if (!mounted && wasMounted_) {
      identity_ = false;
      stopClock();
      log(ui::WARN, "USB disconnected");
    }
    wasMounted_ = mounted;
    if (askedIdentityAt_ && (int32_t)(now - askedIdentityAt_) >= 0) {
      askedIdentityAt_ = 0;
      sendIdentityRequest();
    }

    handleKeys(k, alt);
    serviceNameQueue(now);
    serviceStateRequests(now);
    serviceClock();

    // Incoming clock rate over 1 s windows
    if (now - windowStart_ >= 1000) {
      uint32_t ticks = clocksIn_ - windowTicks_;
      bpmX10_ = ticks * 25 * 1000 / (now - windowStart_);
      windowStart_ = now;
      windowTicks_ = clocksIn_;
    }
  }

  void draw() override {
    uint32_t now = millis();

    // Status
    if (!usb_device_mounted()) {
      ui::row(kRowStatus, ui::WARN, ui::BG, "No USB host (connect SEQTRAK)");
    } else if (identity_ && isSeqtrak_) {
      ui::row(kRowStatus, ui::OK, ui::BG, "SEQTRAK v%d.%d  SysEx in: %s",
              1 + idVersion_ / 10, idVersion_ % 10,
              sysexSeen_ ? "yes" : "none yet");
    } else if (identity_) {
      ui::row(kRowStatus, ui::WARN, ui::BG, "Host is not a SEQTRAK");
    } else {
      ui::row(kRowStatus, ui::DIM, ui::BG, "No ID reply: ALT+DOWN SysEx on");
    }

    // Transport
    uint32_t t = master_ ? ownTicks_ : posTicks_;
    char pos[16];
    snprintf(pos, sizeof(pos), "%lu.%lu.%lu", (unsigned long)(t / 96 + 1),
             (unsigned long)(t / 24 % 4 + 1), (unsigned long)(t / 6 % 4 + 1));
    if (master_) {
      ui::row(kRowTransport, ui::ACCENT, ui::BG, "CLOCK OUT 120.0 bpm  %s",
              pos);
    } else if (bpmX10_) {
      ui::row(kRowTransport, ui::TEXT, ui::BG, "%s %3lu.%lu bpm   %s",
              running_ ? "PLAY" : "STOP", (unsigned long)(bpmX10_ / 10),
              (unsigned long)(bpmX10_ % 10), pos);
    } else {
      ui::row(kRowTransport, ui::DIM, ui::BG, "%s no clock in",
              running_ ? "PLAY" : "STOP");
    }
    ui::hline(0, kRowTransport + 1, ui::W);

    // Tracks
    for (int i = 0; i < seqtrak::NUM_TRACKS; i++) {
      const Track &tr = tracks_[i];
      char note[6] = "-";
      if (tr.lastNote >= 0) {
        midi::noteName(tr.lastNote, note);
      }
      bool active = tr.notes && now - tr.lastAt < 150;
      chargfx_color_t fg = active ? ui::OK : (i == sel_ ? ui::TEXT : ui::DIM);
      chargfx_color_t bg = i == sel_ ? CHARGFX_MIDNIGHT : ui::BG;
      ui::row(kRowTracks + i, fg, bg, "%c%2d %-7s%4lu %-4.4s P%c%c %-7.7s",
              i == sel_ ? '>' : ' ', i + 1, kTrackNames[i],
              (unsigned long)(tr.notes % 10000), note,
              tr.pattern < 0 ? '-' : (char)('1' + tr.pattern),
              soloTrack_ == i + 1 ? 'S' : (tr.muted ? 'M' : ' '),
              nameWait_ == i ? "..." : tr.sound);
    }
    ui::hline(0, kRowLog - 1, ui::W);

    // Log, newest at the bottom
    for (int r = 0; r < kLogRows; r++) {
      int idx = logCount_ - kLogRows + r;
      if (idx < 0) {
        ui::row(kRowLog + r, ui::FAINT, ui::BG, "%s",
                r == 0 && logCount_ == 0 ? " log: CC, SysEx, sent msgs" : "");
      } else {
        const LogLine &l = log_[idx % kLogRows];
        ui::row(kRowLog + r, l.colour, ui::BG, "%s", l.text);
      }
    }

    ui::footer(char_indicator_up_s char_indicator_down_s
               "trk " char_indicator_leftNoRight_s
               char_indicator_rightNoLeft_s "pat ENT note EDIT nam");
  }

private:
  // ---------------------------------------------------------------- keys
  void handleKeys(const Keys &k, bool alt) {
    if (alt) {
      if (k.hit(KEY_UP)) {
        sendIdentityRequest();
      } else if (k.hit(KEY_DOWN)) {
        uint8_t on = 1;
        uint8_t msg[seqtrak::MAX_MESSAGE];
        sendSysex(msg, seqtrak::parameterChange(msg, seqtrak::usbSysexTransmit(),
                                                &on, 1),
                  "SysEx transmit on");
        askedIdentityAt_ = millis() + 200; // then ask again
      } else if (k.hit(KEY_ENTER)) {
        toggleMute();
      } else if (k.hit(KEY_LEFT)) {
        stateRequest_ = 0;
        log(ui::INFO, "asking pattern, mute, solo");
      } else if (k.hit(KEY_EDIT)) {
        nameQueue_ = (1u << seqtrak::NUM_TRACKS) - 1;
        log(ui::INFO, "reading all 11 sound names");
      }
      return;
    }

    if (k.rep(KEY_UP)) {
      sel_ = (sel_ + seqtrak::NUM_TRACKS - 1) % seqtrak::NUM_TRACKS;
    }
    if (k.rep(KEY_DOWN)) {
      sel_ = (sel_ + 1) % seqtrak::NUM_TRACKS;
    }
    if (k.hit(KEY_LEFT)) {
      selectPattern(-1);
    }
    if (k.hit(KEY_RIGHT)) {
      selectPattern(+1);
    }
    if (k.hit(KEY_ENTER)) {
      noteChannel_ = sel_;
      sendChannel(midi::noteOn(noteChannel_ + 1, 60, 100), true);
    }
    if ((k.released & KEY_ENTER) && noteChannel_ >= 0) {
      sendChannel(midi::noteOff(noteChannel_ + 1, 60), false);
      noteChannel_ = -1;
    }
    if (k.hit(KEY_EDIT)) {
      nameQueue_ |= 1u << sel_;
    }
    if (k.hit(KEY_START)) {
      master_ ? stopClock() : startClock();
    }
  }

  // --------------------------------------------------------- test actions
  void selectPattern(int d) {
    Track &tr = tracks_[sel_];
    int p = tr.pattern < 0 ? (d > 0 ? 0 : 5) : (tr.pattern + d + 6) % 6;
    uint8_t v = (uint8_t)p;
    uint8_t msg[seqtrak::MAX_MESSAGE];
    char what[48];
    uint32_t t = master_ ? ownTicks_ : posTicks_;
    snprintf(what, sizeof(what), "T%d pattern %d @%lu.%lu.%lu", sel_ + 1,
             p + 1, (unsigned long)(t / 96 + 1),
             (unsigned long)(t / 24 % 4 + 1), (unsigned long)(t / 6 % 4 + 1));
    if (sendSysex(msg,
                  seqtrak::parameterChange(
                      msg,
                      seqtrak::trackGeneral((uint8_t)sel_,
                                            seqtrak::TRACK_PATTERN_SELECT),
                      &v, 1),
                  what)) {
      tr.pattern = p;
    }
  }

  void toggleMute() {
    Track &tr = tracks_[sel_];
    bool m = !tr.muted;
    uint8_t cc[3] = {(uint8_t)(0xB0 | sel_), 23, (uint8_t)(m ? 127 : 0)};
    if (usb_midi_write(cc, 3)) {
      tr.muted = m;
      log(ui::ACCENT, "> T%d mute %s (CC23)", sel_ + 1, m ? "on" : "off");
    } else {
      log(ui::WARN, "> send failed");
    }
  }

  void startClock() {
    if (!usb_device_mounted()) {
      log(ui::WARN, "no USB host for clock");
      return;
    }
    clockTicksDue = 0;
    ownTicks_ = 0;
    uint8_t start = 0xFA;
    usb_midi_write(&start, 1);
    add_repeating_timer_us(-kClockPeriodUs, clockTimerCallback, nullptr,
                           &timer_);
    master_ = true;
    log(ui::ACCENT, "> START + clock 120 bpm");
  }

  void stopClock() {
    if (!master_) {
      return;
    }
    cancel_repeating_timer(&timer_);
    master_ = false;
    uint8_t stop = 0xFC;
    usb_midi_write(&stop, 1);
    log(ui::ACCENT, "> STOP");
  }

  void serviceClock() {
    // Jitter here is up to one main-loop pass (a few ms): fine for a test,
    // the real engine will send clock from core 1.
    while (master_ && clockTicksDue) {
      clockTicksDue--;
      uint8_t f8 = 0xF8;
      usb_midi_write(&f8, 1);
      ownTicks_++;
    }
  }

  void serviceStateRequests(uint32_t now) {
    if (stateRequest_ < 0 || (int32_t)(now - stateNextAt_) < 0) {
      return;
    }
    // Pattern and mute of each track, then the project's solo track
    seqtrak::Address a;
    if (stateRequest_ < 2 * seqtrak::NUM_TRACKS) {
      int part = stateRequest_ / 2;
      uint8_t offset = (stateRequest_ & 1) ? seqtrak::TRACK_MUTE
                                           : seqtrak::TRACK_PATTERN_SELECT;
      a = seqtrak::trackGeneral((uint8_t)part, offset);
    } else {
      a = seqtrak::projectGeneral(seqtrak::PROJECT_SOLO_TRACK);
    }
    uint8_t msg[seqtrak::MAX_MESSAGE];
    size_t n = seqtrak::parameterRequest(msg, a);
    if (usb_midi_write(msg, n)) {
      stateRequest_++;
      if (stateRequest_ > 2 * seqtrak::NUM_TRACKS) {
        stateRequest_ = -1;
      }
    }
    stateNextAt_ = now + 10;
  }

  void sendIdentityRequest() {
    uint8_t msg[8];
    sendSysex(msg, seqtrak::identityRequest(msg), "identity request");
  }

  // Reads the queued tracks' sound names, one at a time: a whole-sound dump
  // request (docs/flows.md, 3), keeping only the Name block.
  void serviceNameQueue(uint32_t now) {
    if (nameWait_ >= 0) {
      if ((int32_t)(now - nameDeadline_) < 0) {
        return;
      }
      log(ui::WARN, "T%d: no reply (SysEx on?)", nameWait_ + 1);
      nameWait_ = -1;
    }
    if (!nameQueue_ || !usb_device_mounted()) {
      return;
    }
    int part = __builtin_ctz(nameQueue_);
    nameQueue_ &= ~(1u << part);
    uint8_t msg[seqtrak::MAX_MESSAGE];
    size_t n = seqtrak::dumpRequest(msg, seqtrak::soundEditHeader(part));
    if (!usb_midi_write(msg, n)) {
      log(ui::WARN, "> send failed");
      return;
    }
    nameWait_ = part;
    nameDeadline_ = now + kNameTimeoutMs;
    blocks_ = badBlocks_ = 0;
    gotName_ = false;
  }

  // ------------------------------------------------------------- receive
public:
  void onUsbByte(uint8_t b) {
    uint32_t now = millis();
    if (sysex_.feed(b)) {
      onSysex(now);
    }
    midi::Event e;
    if (usbParser_.feed(b, e)) {
      onUsbEvent(e, now);
    }
  }

  void onTrsByte(uint8_t b) {
    midi::Event e;
    if (trsParser_.feed(b, e) && !e.isRealtime()) {
      char desc[20];
      midi::describe(e, desc, sizeof(desc));
      log(CHARGFX_BLUE, "T< %s", desc);
    }
  }

private:
  void onUsbEvent(const midi::Event &e, uint32_t now) {
    if (e.kind == midi::EV_SYSEX) {
      return; // handled by onSysex()
    }
    uint8_t s = e.status();
    switch (s) {
    case 0xF8:
      clocksIn_++;
      if (running_) {
        posTicks_++;
      }
      return;
    case 0xFA:
      running_ = true;
      posTicks_ = 0;
      log(ui::INFO, "< START");
      return;
    case 0xFB:
      running_ = true;
      log(ui::INFO, "< CONTINUE");
      return;
    case 0xFC:
      running_ = false;
      log(ui::INFO, "< STOP");
      return;
    case 0xFE:
      return; // active sensing
    }
    uint8_t ch = s & 0x0F;
    uint8_t type = s & 0xF0;
    if (type == 0x90 && e.bytes[2] > 0 && ch < seqtrak::NUM_TRACKS) {
      Track &tr = tracks_[ch];
      tr.notes++;
      tr.lastNote = e.bytes[1];
      tr.lastAt = now;
      return;
    }
    if ((type == 0x80 || type == 0x90) && ch < seqtrak::NUM_TRACKS) {
      return; // note-offs: not logged
    }
    char desc[20];
    midi::describe(e, desc, sizeof(desc));
    log(ui::TEXT, "< %s", desc);
  }

  void onSysex(uint32_t now) {
    (void)now;
    sysexSeen_ = true;
    if (sysex_.overflowed()) {
      // Keep the address of a long bulk dump: F0 43 0n 7F 1C bh bl 0C ah am al
      const uint8_t *d = sysex_.data();
      if (d[1] == 0x43 && (d[2] & 0xF0) == 0 && d[7] == 0x0C) {
        log(ui::WARN, "< BLK %02X %02X %02X > %u bytes, dropped", d[8], d[9],
            d[10], (unsigned)seqtrak::MAX_MESSAGE);
      } else {
        log(ui::WARN, "< SysEx too long, dropped");
      }
      return;
    }
    seqtrak::Message m = seqtrak::parse(sysex_.data(), sysex_.length());
    const seqtrak::Address &a = m.address;
    switch (m.kind) {
    case seqtrak::Kind::Identity:
      identity_ = true;
      isSeqtrak_ = m.isSeqtrak;
      idVersion_ = m.version;
      log(ui::OK, "< identity: %s v%d.%d", m.isSeqtrak ? "SEQTRAK" : "other",
          1 + m.version / 10, m.version % 10);
      return;
    case seqtrak::Kind::Bulk:
      onBulk(m);
      return;
    case seqtrak::Kind::Parameter:
      onParameter(m);
      log(ui::TEXT, "< PRM %02X %02X %02X = %02X%s", a.high, a.mid, a.low,
          m.dataLength ? m.data[0] : 0, m.dataLength > 1 ? ".." : "");
      return;
    default:
      log(ui::DIM, "< SysEx %u bytes", (unsigned)sysex_.length());
      return;
    }
  }

  // Track General: Pattern Select and Mute, and Project Solo Track, sent by the SEQTRAK when they
  // change on the device, or in answer to a parameter request.
  void onParameter(const seqtrak::Message &m) {
    const seqtrak::Address &a = m.address;
    if (a.high == 0x30 && a.mid == 0x40 &&
        a.low == seqtrak::PROJECT_SOLO_TRACK && m.dataLength &&
        m.data[0] <= seqtrak::NUM_TRACKS) {
      soloTrack_ = m.data[0];
      return;
    }
    uint8_t part = a.mid & 0x0F;
    if (a.high != 0x30 || (a.mid & 0xF0) != 0x50 ||
        part >= seqtrak::NUM_TRACKS || !m.dataLength) {
      return;
    }
    if (a.low == seqtrak::TRACK_PATTERN_SELECT && m.data[0] < 6) {
      tracks_[part].pattern = m.data[0];
    } else if (a.low == seqtrak::TRACK_MUTE) {
      tracks_[part].muted = m.data[0] != 0;
    }
  }

  void onBulk(const seqtrak::Message &m) {
    const seqtrak::Address &a = m.address;
    bool mine = nameWait_ >= 0;
    if (mine) {
      blocks_++;
      if (!m.checksumOk) {
        badBlocks_++;
        log(ui::WARN, "< T%d bad sum %02X %02X %02X %ub", nameWait_ + 1,
            a.high, a.mid, a.low, (unsigned)m.dataLength);
      }
    }
    // Sound Common / Name of the part we asked for
    if (mine && a.high == 0x31 && a.mid == nameWait_ && a.low == 0 &&
        m.checksumOk) {
      Track &tr = tracks_[nameWait_];
      gotName_ = true;
      seqtrak::decodeName(m.data, m.dataLength < 100 ? m.dataLength : 100,
                          tr.sound, sizeof(tr.sound));
      if (!tr.sound[0]) {
        strcpy(tr.sound, "(empty)");
      }
      return;
    }
    // Bulk Footer of the sound edit buffer we asked for: done
    if (mine && a.high == 0x12 && a.mid == 0x02 && a.low == nameWait_) {
      if (!gotName_) {
        strcpy(tracks_[nameWait_].sound, "(no name)");
        log(ui::WARN, "< T%d: no name block 31 %02X 00", nameWait_ + 1,
            nameWait_);
      }
      log(badBlocks_ ? ui::WARN : ui::OK, "< T%d: %d blocks, %d bad sum",
          nameWait_ + 1, blocks_, badBlocks_);
      nameWait_ = -1;
      return;
    }
    if (!mine) {
      log(m.checksumOk ? ui::DIM : ui::WARN, "< BLK %02X %02X %02X %ub %s",
          a.high, a.mid, a.low, (unsigned)m.dataLength,
          m.checksumOk ? "ok" : "BAD SUM");
    }
  }

  // ---------------------------------------------------------------- send
  bool sendSysex(const uint8_t *msg, size_t n, const char *what) {
    if (!n || !usb_midi_write(msg, (uint32_t)n)) {
      log(ui::WARN, "> %s: send failed", what);
      return false;
    }
    log(ui::ACCENT, "> %s", what);
    return true;
  }

  void sendChannel(const midi::Event &e, bool logIt) {
    if (!usb_midi_write(e.bytes, e.len)) {
      log(ui::WARN, "> send failed");
      return;
    }
    if (logIt) {
      char desc[20];
      midi::describe(e, desc, sizeof(desc));
      log(ui::ACCENT, "> %s", desc);
    }
  }

  void log(chargfx_color_t colour, const char *fmt, ...)
      __attribute__((format(printf, 3, 4))) {
    LogLine &l = log_[logCount_ % kLogRows];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(l.text, sizeof(l.text), fmt, ap);
    va_end(ap);
    l.colour = colour;
    logCount_++;
    printf("seqtrak: %s\n", l.text); // also on the debug UART
  }

  Track tracks_[seqtrak::NUM_TRACKS];
  int sel_ = 7; // SYNTH 1
  int noteChannel_ = -1;

  midi::Parser usbParser_, trsParser_;
  seqtrak::Assembler sysex_;

  bool wasMounted_ = false;
  uint32_t askedIdentityAt_ = 0;
  bool identity_ = false, isSeqtrak_ = false, sysexSeen_ = false;
  uint8_t idVersion_ = 0;

  uint32_t nameQueue_ = 0; // bit per part still to read
  int nameWait_ = -1;      // part whose dump is coming in
  uint32_t nameDeadline_ = 0;
  int blocks_ = 0, badBlocks_ = 0;
  bool gotName_ = false;

  // Parameter requests for Pattern Select and Mute of every track, sent one
  // per pass so the USB buffer never overflows: index 0..21, -1 = idle
  int stateRequest_ = -1;
  int soloTrack_ = -1;      // Project Solo Track: 0 off, 1..11, -1 unknown
  uint32_t stateNextAt_ = 0;

  bool running_ = false;
  uint32_t clocksIn_ = 0, posTicks_ = 0;
  uint32_t windowStart_ = 0, windowTicks_ = 0, bpmX10_ = 0;

  bool master_ = false;
  uint32_t ownTicks_ = 0;
  repeating_timer_t timer_;

  LogLine log_[kLogRows];
  int logCount_ = 0;
};

MonitorPage instance;

void MonitorPage::onByte(uint8_t port, uint8_t b) {
  if (port == hub::USB) {
    instance.onUsbByte(b);
  } else {
    instance.onTrsByte(b);
  }
}
} // namespace

Page &monitorPage = instance;
