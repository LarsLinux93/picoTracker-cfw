// Copyright 2026 the picoTracker SEQTRAK firmware authors.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Song page, tracker style: time runs top to bottom. Scenes are made on the
// SEQTRAK; here they are captured and chained.
//
// Song screen (the capture grid)
//   One line per row of the song: the pattern of each of the 11 tracks
//   (. = muted), the scene length (bars, or bars:steps) and the repeats.
//   The LIVE line at the bottom is what the SEQTRAK plays right now.
//     UP/DOWN        pick a line (the top line opens the settings)
//     ENTER          LIVE: capture it as a new last row. Row: its details
//     EDIT+ENTER     capture LIVE and insert it above the row
//     LEFT/RIGHT     repeats of the row
//     EDIT+UP/DOWN   move the row
//     EDIT+RIGHT     copy the row below it; EDIT+LEFT deletes it
//     ALT+ENTER      cue the row (jump when the current pass ends)
//     PLAY           start or stop the own clock
// Row screen: repeats, length, and the fades: only the tracks that come in
//   (muted in the row before) or go out (muted in the row after) are
//   listed, each with a fade length in bars or "cut".
// Settings: lead, loop, clock out, and the song file (Save, Load).
#include "board/platform.h"
#include "midi_hub.h"
#include "pages.h"
#include "pt/ui.h"
#include "seqtrak/sysex.h"
#include "song_state.h"
#include "usb_device.h"
#include <stdio.h>
#include <string.h>

using namespace pt;

namespace {

const char *const kTrackNames[song::kTracks] = {
    "KICK",   "SNARE",   "CLAP",    "HAT 1", "HAT 2",  "PERC 1",
    "PERC 2", "SYNTH 1", "SYNTH 2", "DX",    "SAMPLER"};

// Project Track / General offsets (Data List p.135)
const uint8_t TRACK_VOLUME = 0x00;
const uint8_t TRACK_PATTERN1_STEP = 0x16; // 2 bytes per pattern, 1..6

int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

// "2" = 2 bars, "1:8" = 1 bar and 8 steps
void lengthText(uint8_t steps, char *out, size_t size) {
  if (steps % song::kStepsPerBar == 0) {
    snprintf(out, size, "%d", steps / song::kStepsPerBar);
  } else {
    snprintf(out, size, "%d:%d", steps / song::kStepsPerBar,
             steps % song::kStepsPerBar);
  }
}

// --------------------------------------------------------------------------
// LIVE: reads pattern, mute, volume and pattern lengths of every track with
// parameter requests (one every few ms, so the USB buffer never overflows),
// and follows the Pattern Select changes the SEQTRAK sends by itself (H5).
class Live {
public:
  song::Snapshot snap;
  uint32_t replies = 0;   // parameter replies since the last poll began
  uint32_t lastReplyAt = 0;

  // Queue a full read: 9 values for each of the 11 tracks
  void pollAll() {
    count_ = 0;
    for (uint8_t t = 0; t < song::kTracks; t++) {
      add(t, seqtrak::TRACK_PATTERN_SELECT);
      add(t, seqtrak::TRACK_MUTE);
      add(t, TRACK_VOLUME);
      for (uint8_t p = 0; p < song::kPatterns; p++) {
        add(t, (uint8_t)(TRACK_PATTERN1_STEP + 2 * p));
      }
    }
    next_ = 0;
    replies = 0;
  }
  // Queue pattern and mute of every track
  void pollState() {
    if (busy()) return;
    count_ = 0;
    for (uint8_t t = 0; t < song::kTracks; t++) {
      add(t, seqtrak::TRACK_PATTERN_SELECT);
      add(t, seqtrak::TRACK_MUTE);
    }
    next_ = 0;
  }
  bool busy() const { return next_ < count_; }
  // Requests sent and a moment given for the last replies
  bool done(uint32_t now) const {
    return !busy() && now - lastSentAt_ > 200;
  }

  void service(uint32_t now) {
    if (!busy() || now - lastSentAt_ < 4) return;
    uint8_t msg[seqtrak::MAX_MESSAGE];
    size_t n = seqtrak::parameterRequest(msg, queue_[next_++]);
    usb_midi_write(msg, (uint32_t)n);
    lastSentAt_ = now;
  }

  void onByte(uint8_t b) {
    if (!sysex_.feed(b) || sysex_.overflowed()) return;
    seqtrak::Message m = seqtrak::parse(sysex_.data(), sysex_.length());
    const seqtrak::Address &a = m.address;
    if (m.kind != seqtrak::Kind::Parameter || a.high != 0x30 ||
        (a.mid & 0xF0) != 0x50 || !m.dataLength) {
      return;
    }
    uint8_t t = a.mid & 0x0F;
    if (t >= song::kTracks) return;
    replies++;
    lastReplyAt = millis();
    uint8_t v = m.data[0];
    if (a.low == seqtrak::TRACK_PATTERN_SELECT && v < song::kPatterns) {
      snap.pattern[t] = v;
    } else if (a.low == seqtrak::TRACK_MUTE) {
      if (v) {
        snap.muted |= (uint16_t)(1u << t);
      } else {
        snap.muted &= (uint16_t) ~(1u << t);
      }
    } else if (a.low == TRACK_VOLUME) {
      snap.volume[t] = v & 0x7F;
    } else if (a.low >= TRACK_PATTERN1_STEP &&
               a.low < TRACK_PATTERN1_STEP + 2 * song::kPatterns &&
               !((a.low - TRACK_PATTERN1_STEP) & 1)) {
      int steps = m.dataLength >= 2 ? (m.data[0] << 7 | m.data[1]) : v;
      snap.patternSteps[t][(a.low - TRACK_PATTERN1_STEP) / 2] =
          (uint8_t)clampi(steps, 1, song::kMaxSteps);
    }
  }

private:
  void add(uint8_t t, uint8_t offset) {
    if (count_ < kMax) queue_[count_++] = seqtrak::trackGeneral(t, offset);
  }
  static const int kMax = song::kTracks * 9;
  seqtrak::Address queue_[kMax];
  int count_ = 0, next_ = 0;
  uint32_t lastSentAt_ = 0;
  seqtrak::Assembler sysex_;
};

Live live;

// --------------------------------------------------------------------------
class SongPage : public Page {
public:
  const char *title() const override { return "Song"; }

  void enter() override {
    hub::setListener(onByte);
    live.pollAll();
    pollAt_ = millis() + 1000;
  }
  void exit() override { hub::setListener(nullptr); }

  static void onByte(uint8_t port, uint8_t b) {
    if (port == hub::USB) live.onByte(b);
  }

  void update(const Keys &k) override {
    uint32_t now = millis();
    live.service(now);
    if (capture_ >= 0 && live.done(now)) finishCapture();
    if (capture_ < 0 && !live.busy() && (int32_t)(now - pollAt_) >= 0) {
      live.pollState(); // keep LIVE current
      pollAt_ = now + 1000;
    }
    switch (level_) {
    case 0: updateSong(k); break;
    case 1: updateRow(k); break;
    case 2: updateSettings(k); break;
    }
  }

  void draw() override {
    switch (level_) {
    case 0: drawSong(); break;
    case 1: drawRow(); break;
    case 2: drawSettings(); break;
    }
  }

private:
  song::Song &s() { return songs::song(); }
  song::Engine &e() { return songs::engine(); }

  void setLevel(int l) {
    level_ = l;
    field_ = 0;
    ui::clear();
  }

  void setMessage(const char *m) {
    snprintf(message_, sizeof(message_), "%s", m);
  }

  void togglePlay() {
    if (hub::clockSource() != hub::CLOCK_INTERNAL) {
      setMessage("SEQTRAK clock: start it there");
      return;
    }
    if (hub::running()) {
      hub::stopInternal();
    } else if (s().length == 0) {
      setMessage("capture a scene first");
    } else {
      hub::startInternal();
    }
  }

  // ------------------------------------------------------------- capture
  // mode: insert at `at`, or replace the scene of row `at`
  void startCapture(int at, bool replace) {
    if (!usb_device_mounted()) {
      setMessage("no SEQTRAK (USB)");
      return;
    }
    if (!replace && s().length >= song::kRows) {
      setMessage("song is full (64 rows)");
      return;
    }
    capture_ = at;
    captureReplace_ = replace;
    live.pollAll();
    setMessage("capturing..");
  }

  void finishCapture() {
    int at = capture_;
    capture_ = -1;
    if (live.replies == 0) {
      setMessage("no reply: SysEx on? (Monitor)");
      return;
    }
    song::Row row = live.snap.toRow();
    song::Song &so = s();
    if (captureReplace_ && at < so.length) {
      song::Row &r = so.rows[at];
      memcpy(r.pattern, row.pattern, sizeof(r.pattern));
      r.muted = row.muted;
      memcpy(r.volume, row.volume, sizeof(r.volume));
      r.steps = row.steps;
      setMessage("scene replaced");
    } else if (so.insert((uint8_t)at, row)) {
      sel_ = at;
      setMessage(live.replies < song::kTracks * 9 ? "captured (replies missing)"
                                                  : "captured");
    }
  }

  // ---------------------------------------------------------------- song
  // sel_: -1 = settings line, 0..length-1 = rows, length = LIVE
  static const int kVisible = 15;
  static const int kRowHeader = ui::ROW_FIRST + 2; // 4
  static const int kRowFirst = kRowHeader + 1;     // 5..19
  static const int kRowLive = ui::ROW_LAST - 1;    // 20

  void updateSong(const Keys &k) {
    song::Song &so = s();
    bool edit = k.held & KEY_EDIT, alt = k.held & KEY_ALT;
    if (sel_ > so.length) sel_ = so.length;
    if (k.hit(KEY_START)) togglePlay();
    bool onRow = sel_ >= 0 && sel_ < so.length;
    if (edit) {
      if (!onRow) return;
      if (k.hit(KEY_ENTER)) {
        startCapture(sel_, false); // above this row
      } else if (k.rep(KEY_UP) && so.move((uint8_t)sel_, -1)) {
        sel_--;
      } else if (k.rep(KEY_DOWN) && so.move((uint8_t)sel_, 1)) {
        sel_++;
      } else if (k.hit(KEY_RIGHT)) {
        if (so.insert((uint8_t)(sel_ + 1), so.rows[sel_])) {
          sel_++;
        } else {
          setMessage("song is full (64 rows)");
        }
      } else if (k.hit(KEY_LEFT)) {
        so.remove((uint8_t)sel_);
        ui::clear();
      }
      return;
    }
    if (k.rep(KEY_UP) && sel_ > -1) sel_--;
    if (k.rep(KEY_DOWN) && sel_ < so.length) sel_++;
    if (k.hit(KEY_ENTER)) {
      if (sel_ < 0) {
        setLevel(2);
      } else if (sel_ == so.length) {
        startCapture(so.length, false);
      } else if (alt) {
        e().cue((uint8_t)sel_);
        setMessage(hub::running() ? "cued: jumps after this pass"
                                  : "cued: starts here");
      } else {
        setLevel(1);
      }
      return;
    }
    int d = k.rep(KEY_RIGHT) ? 1 : (k.rep(KEY_LEFT) ? -1 : 0);
    if (d && onRow) {
      song::Row &r = so.rows[sel_];
      r.repeats = (uint8_t)clampi(r.repeats + d, 1, song::kMaxRepeats);
    }
  }

  // " 1 2 . 3 ..." : pattern per track, '.' when muted
  static void tracksText(const song::Row &r, char *out) {
    for (uint8_t t = 0; t < song::kTracks; t++) {
      out[2 * t] = ' ';
      out[2 * t + 1] = r.isMuted(t) ? '.' : (char)('1' + r.pattern[t]);
    }
    out[2 * song::kTracks] = 0;
  }

  void drawSong() {
    song::Song &so = s();
    song::Engine &en = e();
    bool playing = en.playing() && hub::running();
    int y = ui::ROW_FIRST;
    if (playing) {
      const song::Row &r = so.rows[en.row()];
      ui::row(y, ui::OK, ui::BG, " PLAY row %d/%d  x%d/%d", en.row() + 1,
              so.length, en.repeat() + 1, r.repeats);
    } else {
      ui::row(y, ui::DIM, ui::BG, " %s  %d rows  %s clock",
              en.finished() ? "END " : "stop", so.length,
              hub::clockSource() == hub::CLOCK_INTERNAL ? "own" : "SEQTRAK");
    }
    bool ss = sel_ < 0;
    ui::row(y + 1, ss ? ui::BG : ui::DIM, ss ? ui::DIM : ui::BG,
            " Settings, file %02d", file_);
    ui::row(kRowHeader, ui::FAINT, ui::BG, "%s",
            " ## 1 2 3 4 5 6 7 8 9 A B LEN RP");

    // Scroll so the selected row is visible
    int target = sel_ < 0 ? 0 : (sel_ >= so.length ? so.length - 1 : sel_);
    if (target < top_) top_ = target;
    if (target >= top_ + kVisible) top_ = target - kVisible + 1;
    if (top_ < 0) top_ = 0;
    for (int i = 0; i < kVisible; i++) {
      int r = top_ + i;
      if (r >= so.length) {
        ui::row(kRowFirst + i, ui::FAINT, ui::BG, "%s",
                r == so.length && so.length == 0 ? " (ENTER on LIVE captures)"
                                                 : "");
        continue;
      }
      const song::Row &row = so.rows[r];
      bool playingRow = playing && en.row() == r;
      char mark = playingRow ? '>' : (en.cued() == r ? '*' : ' ');
      char tracks[2 * song::kTracks + 1], len[8];
      tracksText(row, tracks);
      lengthText(row.steps, len, sizeof(len));
      bool s = r == sel_;
      chargfx_color_t fg = playingRow ? ui::OK : ui::TEXT;
      ui::row(kRowFirst + i, s ? ui::BG : fg, s ? fg : ui::BG,
              "%c%02d%s %-4s%2d", mark, r + 1, tracks, len, row.repeats);
    }

    // LIVE: what the SEQTRAK plays now
    song::Row lr = live.snap.toRow();
    char tracks[2 * song::kTracks + 1], len[8];
    tracksText(lr, tracks);
    lengthText(lr.steps, len, sizeof(len));
    bool s = sel_ == so.length;
    chargfx_color_t fg = capture_ >= 0 ? ui::INFO : ui::ACCENT;
    ui::row(kRowLive, s ? ui::BG : fg, s ? fg : ui::BG, "LIV%s %-4s",
            tracks, len);
    ui::row(ui::ROW_LAST, ui::ACCENT, ui::BG, " %s", message_);
    if (sel_ == so.length) {
      ui::footer(char_key_enter_s " capture  PLAY start/stop");
    } else {
      ui::footer(char_key_enter_s " row  EDIT+" char_key_enter_s
                                  " insert LIVE  ALT+" char_key_enter_s " cue");
    }
  }

  // ----------------------------------------------------------------- row
  // Fields: 0 scene (ENTER sends it, EDIT+ENTER recaptures), 1 repeats,
  // 2 length, then one per fade-in track, then one per fade-out track.
  int fadeTracks(uint8_t r, int8_t *track, bool *in) {
    song::Song &so = s();
    uint16_t fi = so.fadeInTracks(r), fo = so.fadeOutTracks(r);
    int n = 0;
    for (uint8_t t = 0; t < song::kTracks; t++) {
      if ((fi >> t) & 1) {
        track[n] = (int8_t)t;
        in[n++] = true;
      }
    }
    for (uint8_t t = 0; t < song::kTracks; t++) {
      if ((fo >> t) & 1) {
        track[n] = (int8_t)t;
        in[n++] = false;
      }
    }
    return n;
  }

  void updateRow(const Keys &k) {
    song::Song &so = s();
    if (sel_ < 0 || sel_ >= so.length) {
      setLevel(0);
      return;
    }
    if (k.hit(KEY_ALT)) {
      setLevel(0);
      return;
    }
    if (k.hit(KEY_START)) togglePlay();
    song::Row &r = so.rows[sel_];
    int8_t track[2 * song::kTracks];
    bool in[2 * song::kTracks];
    int n = fadeTracks((uint8_t)sel_, track, in);
    int count = 3 + n;
    if (field_ >= count) field_ = count - 1;
    bool edit = k.held & KEY_EDIT;
    if (k.rep(KEY_UP)) field_ = (field_ + count - 1) % count;
    if (k.rep(KEY_DOWN)) field_ = (field_ + 1) % count;
    if (field_ == 0 && k.hit(KEY_ENTER)) {
      if (edit) {
        startCapture(sel_, true);
      } else {
        e().sendRow((uint8_t)sel_);
        setMessage("scene sent");
      }
      return;
    }
    int d = k.rep(KEY_RIGHT) ? 1 : (k.rep(KEY_LEFT) ? -1 : 0);
    if (!d) return;
    switch (field_) {
    case 0: break;
    case 1:
      r.repeats = (uint8_t)clampi(r.repeats + d * (edit ? 10 : 1), 1,
                                  song::kMaxRepeats);
      break;
    case 2:
      r.steps = (uint8_t)clampi(r.steps + d * (edit ? song::kStepsPerBar : 1),
                                1, song::kMaxSteps);
      break;
    default: {
      int i = field_ - 3;
      uint8_t &bars = in[i] ? r.fadeIn[track[i]] : r.fadeOut[track[i]];
      bars = (uint8_t)clampi(bars + d, 0, song::kMaxFadeBars);
    }
    }
  }

  void drawRow() {
    song::Song &so = s();
    if (sel_ < 0 || sel_ >= so.length) return;
    song::Row &r = so.rows[sel_];
    int8_t track[2 * song::kTracks];
    bool in[2 * song::kTracks];
    int n = fadeTracks((uint8_t)sel_, track, in);
    int y = ui::ROW_FIRST;
    ui::row(y, ui::ACCENT, ui::BG, " Row %02d of %d", sel_ + 1, so.length);
    y += 2;
    char tracks[2 * song::kTracks + 1], len[8];
    tracksText(r, tracks);
    lengthText(r.steps, len, sizeof(len));
    auto line = [&](int f, const char *label, const char *value) {
      bool s = f == field_;
      ui::row(y++, s ? ui::BG : ui::TEXT, s ? ui::TEXT : ui::BG, " %-12s %s",
              label, value);
    };
    line(0, "Scene", tracks);
    char v[40];
    snprintf(v, sizeof(v), "x%d", r.repeats);
    line(1, "Repeats", v);
    snprintf(v, sizeof(v), "%s bars (%d steps)", len, r.steps);
    line(2, "Length", v);
    y++;
    int first = 3;
    for (int pass = 0; pass < 2; pass++) {
      bool wantIn = pass == 0;
      bool any = false;
      ui::row(y++, ui::DIM, ui::BG, " %s", wantIn ? "Fade in (muted before)"
                                                   : "Fade out (muted after)");
      for (int i = 0; i < n; i++) {
        if (in[i] != wantIn) continue;
        any = true;
        uint8_t bars = in[i] ? r.fadeIn[track[i]] : r.fadeOut[track[i]];
        if (bars) {
          snprintf(v, sizeof(v), "%d bar%s", bars, bars == 1 ? "" : "s");
        } else {
          snprintf(v, sizeof(v), "cut");
        }
        char label[16];
        snprintf(label, sizeof(label), "  %s", kTrackNames[track[i]]);
        line(first + i, label, v);
      }
      if (!any) {
        ui::row(y++, ui::FAINT, ui::BG, "   %s",
                wantIn ? "no track comes in" : "no track goes out");
      }
    }
    while (y < ui::ROW_LAST) ui::row(y++, ui::TEXT, ui::BG, "%s", "");
    ui::row(ui::ROW_LAST, ui::ACCENT, ui::BG, " %s", message_);
    if (field_ == 0) {
      ui::footer(char_key_enter_s " send  EDIT+" char_key_enter_s
                                  " recapture  ALT back");
    } else {
      ui::footer(char_indicator_leftNoRight_s char_indicator_rightNoLeft_s
                 " change  EDIT: big steps  ALT back");
    }
  }

  // ------------------------------------------------------------ settings
  enum SetField { S_LEAD, S_LOOP, S_CLOCK_OUT, S_FILE, S_SAVE, S_LOAD, S_COUNT };

  void updateSettings(const Keys &k) {
    if (k.hit(KEY_ALT)) {
      setLevel(0);
      return;
    }
    if (k.rep(KEY_UP)) field_ = (field_ + S_COUNT - 1) % S_COUNT;
    if (k.rep(KEY_DOWN)) field_ = (field_ + 1) % S_COUNT;
    song::Song &so = s();
    if (k.hit(KEY_ENTER) && (field_ == S_SAVE || field_ == S_LOAD)) {
      char err[32] = "";
      bool ok = field_ == S_SAVE ? songs::save(file_, err, sizeof(err))
                                 : songs::load(file_, err, sizeof(err));
      if (ok && !err[0]) {
        snprintf(err, sizeof(err), "%s song%02d",
                 field_ == S_SAVE ? "saved" : "loaded", file_);
      }
      setMessage(err);
      return;
    }
    int d = k.rep(KEY_RIGHT) ? 1 : (k.rep(KEY_LEFT) ? -1 : 0);
    if (!d) return;
    switch (field_) {
    case S_LEAD: so.lead = (uint8_t)clampi(so.lead + d, 0, 23); break;
    case S_LOOP: so.loop = !so.loop; break;
    case S_CLOCK_OUT: hub::setClockOut(!hub::clockOut()); break;
    case S_FILE: file_ = clampi(file_ + d, 1, songs::kFiles); break;
    default: break;
    }
  }

  void drawSettings() {
    song::Song &so = s();
    int y = ui::ROW_FIRST;
    ui::row(y, ui::ACCENT, ui::BG, " Song settings");
    y += 2;
    for (int f = 0; f < S_COUNT; f++) {
      char label[24], value[20] = "";
      switch (f) {
      case S_LEAD:
        snprintf(label, sizeof(label), "Lead ticks");
        snprintf(value, sizeof(value), "%d", so.lead);
        break;
      case S_LOOP:
        snprintf(label, sizeof(label), "At the end");
        snprintf(value, sizeof(value), "%s", so.loop ? "loop" : "stop");
        break;
      case S_CLOCK_OUT:
        snprintf(label, sizeof(label), "Own clock to SEQ");
        snprintf(value, sizeof(value), "%s", hub::clockOut() ? "on" : "off");
        break;
      case S_FILE:
        snprintf(label, sizeof(label), "File");
        snprintf(value, sizeof(value), "song%02d.txt", file_);
        break;
      case S_SAVE: snprintf(label, sizeof(label), "  Save (ENTER)"); break;
      case S_LOAD: snprintf(label, sizeof(label), "  Load (ENTER)"); break;
      }
      bool sel = f == field_;
      ui::row(y + f, sel ? ui::BG : ui::TEXT, sel ? ui::TEXT : ui::BG,
              " %-17s %s", label, value);
    }
    ui::row(ui::ROW_LAST, ui::ACCENT, ui::BG, " %s", message_);
    ui::footer(char_indicator_leftNoRight_s char_indicator_rightNoLeft_s
               " change  ALT back");
  }

  int level_ = 0; // 0 song, 1 row, 2 settings
  int sel_ = 0;
  int top_ = 0;
  int field_ = 0;
  int file_ = 1;
  int capture_ = -1; // row the capture goes to, -1 = none
  bool captureReplace_ = false;
  uint32_t pollAt_ = 0;
  char message_[32] = "";
};

SongPage instance;
} // namespace

Page &songPage = instance;
