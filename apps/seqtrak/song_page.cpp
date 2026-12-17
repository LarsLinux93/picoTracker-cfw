// Copyright 2026 the picoTracker SEQTRAK firmware authors.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Song page: rows of scenes with bars, repeats and automation lanes.
// Four levels on one page; ALT goes back one level.
//   song      UP/DOWN pick the settings line or a row. ENTER edits it.
//             LEFT/RIGHT change the row's scene. EDIT inserts a copy of
//             the row, ALT+EDIT deletes it. ALT+ENTER cues the row (jump at
//             the next bar line, or start there). PLAY starts or stops the
//             own clock.
//   row       Scene, Bars, Repeats and from/to/shape of the 4 lanes.
//             ENTER on Scene opens it. Hold EDIT for steps of 10.
//   scene     pattern and mute of the 11 tracks, and the solo track.
//             ENTER sends the scene to the SEQTRAK now.
//   settings  beats per bar, lead, loop, clock out, the lanes' targets,
//             and the song file: ENTER on Save or Load.
#include "midi_hub.h"
#include "modgen/envelope.h"
#include "pages.h"
#include "pt/ui.h"
#include "song_state.h"
#include <stdio.h>
#include <string.h>

using namespace pt;

namespace {

const char *const kTrackNames[song::kTracks] = {
    "KICK", "SNARE", "CLAP", "HAT 1", "HAT 2", "PERC 1",
    "PERC 2", "SYNTH 1", "SYNTH 2", "DX", "SAMPLER"};

int stepValue(const Keys &k) {
  int d = k.rep(KEY_RIGHT) ? 1 : (k.rep(KEY_LEFT) ? -1 : 0);
  return (k.held & KEY_EDIT) ? d * 10 : d;
}

int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

// "-" for KEEP, else the number
void keepText(int v, char *out, size_t size) {
  if (v < 0) {
    snprintf(out, size, "-");
  } else {
    snprintf(out, size, "%d", v);
  }
}

// One character per lane: - nothing, = set, / up, \ down, ~ carry on
char laneGlyph(const song::LaneStep &l) {
  if (l.from == song::KEEP && l.to == song::KEEP) return '-';
  if (l.from == song::KEEP) return '~';
  if (l.to == song::KEEP || l.to == l.from) return '=';
  return l.to > l.from ? '/' : '\\';
}

class SongPage : public Page {
public:
  const char *title() const override { return "Song"; }

  void update(const Keys &k) override {
    switch (level_) {
    case 0: updateSong(k); break;
    case 1: updateRow(k); break;
    case 2: updateScene(k); break;
    case 3: updateSettings(k); break;
    }
  }

  void draw() override {
    switch (level_) {
    case 0: drawSong(); break;
    case 1: drawRow(); break;
    case 2: drawScene(); break;
    case 3: drawSettings(); break;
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

  void togglePlay() {
    if (hub::clockSource() != hub::CLOCK_INTERNAL) {
      setMessage("SEQTRAK clock: start it there");
      return;
    }
    if (hub::running()) {
      hub::stopInternal();
    } else {
      hub::startInternal();
    }
  }

  void setMessage(const char *m) {
    snprintf(message_, sizeof(message_), "%s", m);
  }

  // ---------------------------------------------------------------- song
  static const int kVisible = 14;

  void updateSong(const Keys &k) {
    song::Song &so = s();
    if (k.hit(KEY_START)) togglePlay();
    if (k.rep(KEY_UP) && sel_ > -1) sel_--;
    if (k.rep(KEY_DOWN) && sel_ + 1 < so.length) sel_++;
    if (sel_ < 0) {
      if (k.hit(KEY_ENTER)) setLevel(3);
      return;
    }
    if (k.hit(KEY_ENTER)) {
      if (k.held & KEY_ALT) {
        e().cue((uint8_t)sel_);
        setMessage(hub::running() ? "cued: jumps at the bar line"
                                  : "cued: starts here");
      } else {
        setLevel(1);
      }
      return;
    }
    if (k.hit(KEY_EDIT)) {
      if (k.held & KEY_ALT) {
        if (so.deleteRow((uint8_t)sel_)) {
          if (sel_ >= so.length) sel_ = so.length - 1;
          ui::clear();
        }
      } else if (so.insertRow((uint8_t)sel_)) {
        sel_++;
      } else {
        setMessage("song is full (64 rows)");
      }
      return;
    }
    int d = k.rep(KEY_RIGHT) ? 1 : (k.rep(KEY_LEFT) ? -1 : 0);
    if (d) {
      song::Row &r = so.rows[sel_];
      r.scene = (uint8_t)clampi(r.scene + d, 0, song::kScenes - 1);
    }
  }

  void drawSong() {
    song::Song &so = s();
    song::Engine &en = e();
    int y = ui::ROW_FIRST;
    if (en.playing() && hub::running()) {
      const song::Row &r = so.rows[en.row()];
      ui::row(y, ui::OK, ui::BG, " PLAY row %d/%d bar %d/%d rep %d/%d",
              en.row() + 1, so.length, en.bar() + 1, r.bars, en.repeat() + 1,
              r.repeats);
    } else {
      ui::row(y, ui::DIM, ui::BG, " %s  %d rows  %s clock",
              en.finished() ? "END " : "stop", so.length,
              hub::clockSource() == hub::CLOCK_INTERNAL ? "own" : "SEQTRAK");
    }
    y++;
    bool ss = sel_ < 0;
    ui::row(y, ss ? ui::BG : ui::TEXT, ss ? ui::TEXT : ui::BG,
            " Settings, lanes, file %d", file_);
    y += 2;
    // Scroll so the selected row is visible
    int first = top_;
    if (sel_ >= 0 && sel_ < first) first = sel_;
    if (sel_ >= first + kVisible) first = sel_ - kVisible + 1;
    top_ = first;
    for (int i = 0; i < kVisible; i++) {
      int r = first + i;
      if (r >= so.length) {
        ui::row(y + i, ui::TEXT, ui::BG, "%s", "");
        continue;
      }
      const song::Row &row = so.rows[r];
      bool playingRow = en.playing() && hub::running() && en.row() == r;
      char mark = playingRow ? '>' : (en.cued() == r ? '*' : ' ');
      char lanes[song::kLanes + 1];
      for (int l = 0; l < song::kLanes; l++) lanes[l] = laneGlyph(row.lanes[l]);
      lanes[song::kLanes] = 0;
      bool s = r == sel_;
      chargfx_color_t fg = playingRow ? ui::OK : ui::TEXT;
      ui::row(y + i, s ? ui::BG : fg, s ? fg : ui::BG,
              "%c%2d scene %-2d %2d bar x%-2d %s", mark, r + 1, row.scene + 1,
              row.bars, row.repeats, lanes);
    }
    ui::row(ui::ROW_LAST, ui::ACCENT, ui::BG, " %s", message_);
    ui::footer(char_key_enter_s " edit EDIT copy ALT+" char_key_enter_s
                                " cue PLAY");
  }

  // ----------------------------------------------------------------- row
  enum RowField { R_SCENE, R_BARS, R_REPEATS, R_LANE1, R_COUNT = R_LANE1 + 3 * song::kLanes };

  void updateRow(const Keys &k) {
    if (k.hit(KEY_ALT)) {
      setLevel(0);
      return;
    }
    if (k.hit(KEY_START)) togglePlay();
    if (k.rep(KEY_UP)) field_ = (field_ + R_COUNT - 1) % R_COUNT;
    if (k.rep(KEY_DOWN)) field_ = (field_ + 1) % R_COUNT;
    song::Row &r = s().rows[sel_];
    if (field_ == R_SCENE && k.hit(KEY_ENTER)) {
      scene_ = r.scene;
      setLevel(2);
      return;
    }
    int d = stepValue(k);
    if (!d) return;
    switch (field_) {
    case R_SCENE: r.scene = (uint8_t)clampi(r.scene + d, 0, song::kScenes - 1); break;
    case R_BARS: r.bars = (uint8_t)clampi(r.bars + d, 1, 64); break;
    case R_REPEATS: r.repeats = (uint8_t)clampi(r.repeats + d, 1, 16); break;
    default: {
      int lane = (field_ - R_LANE1) / 3, part = (field_ - R_LANE1) % 3;
      song::LaneStep &ls = r.lanes[lane];
      if (part == 0) ls.from = (int8_t)clampi(ls.from + d, -1, 127);
      if (part == 1) ls.to = (int8_t)clampi(ls.to + d, -1, 127);
      if (part == 2) {
        ls.shape = (uint8_t)clampi(ls.shape + d, 0, modgen::ENV_SHAPE_LAST - 1);
      }
    }
    }
  }

  void laneName(int lane, char *out, size_t size) {
    const song::Lane &l = s().lanes[lane];
    if (l.kind == song::LANE_OFF) {
      snprintf(out, size, "L%d off", lane + 1);
    } else if (l.kind == song::LANE_VOLUME) {
      snprintf(out, size, "L%d vol %s", lane + 1, kTrackNames[l.channel % 11]);
    } else {
      snprintf(out, size, "L%d CC%d ch%d", lane + 1, l.cc, l.channel + 1);
    }
  }

  void drawRow() {
    song::Row &r = s().rows[sel_];
    int y = ui::ROW_FIRST;
    ui::row(y, ui::ACCENT, ui::BG, " Row %d", sel_ + 1);
    y += 2;
    for (int f = 0; f < R_COUNT; f++) {
      char label[20], value[16];
      if (f == R_SCENE) {
        snprintf(label, sizeof(label), "Scene");
        snprintf(value, sizeof(value), "%d", r.scene + 1);
      } else if (f == R_BARS) {
        snprintf(label, sizeof(label), "Bars");
        snprintf(value, sizeof(value), "%d", r.bars);
      } else if (f == R_REPEATS) {
        snprintf(label, sizeof(label), "Repeats");
        snprintf(value, sizeof(value), "%d", r.repeats);
      } else {
        int lane = (f - R_LANE1) / 3, part = (f - R_LANE1) % 3;
        const song::LaneStep &ls = r.lanes[lane];
        if (part == 0) {
          laneName(lane, label, sizeof(label));
          keepText(ls.from, value, sizeof(value));
        } else if (part == 1) {
          snprintf(label, sizeof(label), "  to");
          keepText(ls.to, value, sizeof(value));
        } else {
          snprintf(label, sizeof(label), "  shape");
          snprintf(value, sizeof(value), "%s", modgen::kEnvShapeLabels[ls.shape]);
        }
      }
      bool sel = f == field_;
      ui::row(y + f, sel ? ui::BG : ui::TEXT, sel ? ui::TEXT : ui::BG,
              " %-16s %s", label, value);
    }
    ui::row(ui::ROW_LAST, ui::DIM, ui::BG, " - = keep  EDIT+arrows: 10");
    ui::footer(char_indicator_leftNoRight_s char_indicator_rightNoLeft_s
               " change  " char_key_enter_s " scene  ALT back");
  }

  // --------------------------------------------------------------- scene
  // field_: 0..21 = track t pattern (even) / mute (odd), 22 = solo
  void updateScene(const Keys &k) {
    if (k.hit(KEY_ALT)) {
      setLevel(1);
      field_ = R_SCENE;
      return;
    }
    song::Scene &sc = s().scenes[scene_];
    if (k.hit(KEY_ENTER)) {
      e().sendScene((uint8_t)scene_);
      setMessage("scene sent");
    }
    if (k.rep(KEY_UP)) field_ = field_ >= 2 ? field_ - 2 : 22;
    if (k.rep(KEY_DOWN)) field_ = field_ == 22 ? 0 : (field_ + 2 > 22 ? 22 : field_ + 2);
    if (field_ < 22 && (k.rep(KEY_RIGHT) || k.rep(KEY_LEFT)) &&
        (k.held & KEY_EDIT)) {
      field_ ^= 1; // EDIT+LEFT/RIGHT: switch column
      return;
    }
    int d = k.rep(KEY_RIGHT) ? 1 : (k.rep(KEY_LEFT) ? -1 : 0);
    if (!d) return;
    if (field_ == 22) {
      sc.solo = (int8_t)clampi(sc.solo + d, -1, song::kTracks);
    } else if (field_ & 1) {
      int8_t &m = sc.mute[field_ / 2];
      m = (int8_t)clampi(m + d, -1, 1);
    } else {
      int8_t &p = sc.pattern[field_ / 2];
      p = (int8_t)clampi(p + d, -1, 5);
    }
  }

  void drawScene() {
    song::Scene &sc = s().scenes[scene_];
    int y = ui::ROW_FIRST;
    ui::row(y, ui::ACCENT, ui::BG, " Scene %d (row %d)", scene_ + 1, sel_ + 1);
    y += 2;
    for (int t = 0; t < song::kTracks; t++) {
      char pat[4], mute[4];
      if (sc.pattern[t] < 0) {
        snprintf(pat, sizeof(pat), "-");
      } else {
        snprintf(pat, sizeof(pat), "%d", sc.pattern[t] + 1);
      }
      snprintf(mute, sizeof(mute), "%s",
               sc.mute[t] < 0 ? "-" : (sc.mute[t] ? "on" : "off"));
      bool rowSel = field_ / 2 == t && field_ < 22;
      chargfx_color_t fg = rowSel ? ui::TEXT : ui::DIM;
      // The selected column is shown in brackets
      bool onPat = rowSel && !(field_ & 1), onMute = rowSel && (field_ & 1);
      ui::row(y + t, fg, ui::BG, " %2d %-8s pattern%c%s%c mute%c%s%c", t + 1,
              kTrackNames[t], onPat ? '[' : ' ', pat, onPat ? ']' : ' ',
              onMute ? '[' : ' ', mute, onMute ? ']' : ' ');
    }
    char solo[12];
    if (sc.solo < 0) {
      snprintf(solo, sizeof(solo), "-");
    } else if (sc.solo == 0) {
      snprintf(solo, sizeof(solo), "off");
    } else {
      snprintf(solo, sizeof(solo), "%s", kTrackNames[sc.solo - 1]);
    }
    bool ss = field_ == 22;
    ui::row(y + song::kTracks + 1, ss ? ui::BG : ui::TEXT,
            ss ? ui::TEXT : ui::BG, " Solo  %s", solo);
    ui::row(y + song::kTracks + 3, ui::DIM, ui::BG,
            " - = keep. EDIT+arrow: column");
    ui::row(ui::ROW_LAST, ui::ACCENT, ui::BG, " %s", message_);
    ui::footer(char_key_enter_s " send now  ALT back");
  }

  // ------------------------------------------------------------ settings
  enum SetField {
    S_BEATS, S_LEAD, S_LOOP, S_CLOCK_OUT, S_LANE1,
    S_FILE = S_LANE1 + 3 * song::kLanes, S_SAVE, S_LOAD, S_COUNT
  };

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
        snprintf(err, sizeof(err), "%s song%02d", field_ == S_SAVE ? "saved" : "loaded", file_);
      }
      setMessage(err);
      if (sel_ >= so.length) sel_ = so.length - 1;
      return;
    }
    int d = stepValue(k);
    if (!d) return;
    switch (field_) {
    case S_BEATS: so.beatsPerBar = (uint8_t)clampi(so.beatsPerBar + d, 1, 8); break;
    case S_LEAD: so.lead = (uint8_t)clampi(so.lead + d, 0, 23); break;
    case S_LOOP: so.loop = !so.loop; break;
    case S_CLOCK_OUT: hub::setClockOut(!hub::clockOut()); break;
    case S_FILE: file_ = clampi(file_ + d, 1, songs::kFiles); break;
    case S_SAVE:
    case S_LOAD: break;
    default: {
      song::Lane &l = so.lanes[(field_ - S_LANE1) / 3];
      int part = (field_ - S_LANE1) % 3;
      if (part == 0) l.kind = (uint8_t)clampi(l.kind + d, 0, song::LANE_KINDS - 1);
      if (part == 1) l.channel = (uint8_t)clampi(l.channel + d, 0, 15);
      if (part == 2) l.cc = (uint8_t)clampi(l.cc + d, 0, 127);
    }
    }
  }

  void drawSettings() {
    song::Song &so = s();
    int y = ui::ROW_FIRST;
    for (int f = 0; f < S_COUNT; f++) {
      char label[20], value[20];
      value[0] = 0;
      switch (f) {
      case S_BEATS:
        snprintf(label, sizeof(label), "Beats/bar");
        snprintf(value, sizeof(value), "%d", so.beatsPerBar);
        break;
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
      case S_SAVE:
        snprintf(label, sizeof(label), "  Save (ENTER)");
        break;
      case S_LOAD:
        snprintf(label, sizeof(label), "  Load (ENTER)");
        break;
      default: {
        int lane = (f - S_LANE1) / 3, part = (f - S_LANE1) % 3;
        const song::Lane &l = so.lanes[lane];
        if (part == 0) {
          snprintf(label, sizeof(label), "Lane %d", lane + 1);
          snprintf(value, sizeof(value), "%s",
                   l.kind == song::LANE_OFF  ? "off"
                   : l.kind == song::LANE_CC ? "CC"
                                             : "track volume");
        } else if (part == 1) {
          snprintf(label, sizeof(label), "  channel");
          if (l.channel < song::kTracks) {
            snprintf(value, sizeof(value), "%d %s", l.channel + 1,
                     kTrackNames[l.channel]);
          } else {
            snprintf(value, sizeof(value), "%d", l.channel + 1);
          }
        } else {
          snprintf(label, sizeof(label), "  CC");
          snprintf(value, sizeof(value), "%s",
                   l.kind == song::LANE_VOLUME ? "7" : "");
          if (l.kind != song::LANE_VOLUME) {
            snprintf(value, sizeof(value), "%d", l.cc);
          }
        }
      }
      }
      bool sel = f == field_;
      ui::row(y + f, sel ? ui::BG : ui::TEXT, sel ? ui::TEXT : ui::BG,
              " %-17s %s", label, value);
    }
    ui::row(ui::ROW_LAST, ui::ACCENT, ui::BG, " %s", message_);
    ui::footer(char_indicator_leftNoRight_s char_indicator_rightNoLeft_s
               " change  ALT back");
  }

  int level_ = 0;
  int sel_ = 0;   // -1 = settings line, else a row
  int top_ = 0;
  int field_ = 0;
  int scene_ = 0;
  int file_ = 1;
  char message_[32] = "";
};

SongPage instance;
} // namespace

Page &songPage = instance;
