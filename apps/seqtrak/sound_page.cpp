// Copyright 2026 the picoTracker SEQTRAK firmware authors.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Sound page (patch editor step 1, a debug view): reads one track's whole
// sound from the SEQTRAK into a SoundImage and lists every value, block by
// block, as the spec tables name and format it. EDIT+LEFT/RIGHT changes the
// selected value and sends it at once, to check the tables on hardware.
//
//   row 2   track, sound name
//   row 3   blocks received / expected, rejected, reading
//   row 4   block (Name, General, Ins A/B, LFO, Arp, Element n, DX, Op n)
//   6..21   parameters of that block
#include "board/platform.h"
#include "midi_hub.h"
#include "pages.h"
#include "pt/ui.h"
#include "seqtrak/params.h"
#include "seqtrak/sound_image.h"
#include "seqtrak/sysex.h"
#include "usb_device.h"
#include <stdio.h>
#include <string.h>

using namespace pt;

namespace {

const char *const kTrackNames[seqtrak::NUM_TRACKS] = {
    "KICK",   "SNARE",   "CLAP",    "HAT 1", "HAT 2",  "PERC 1",
    "PERC 2", "SYNTH 1", "SYNTH 2", "DX",    "SAMPLER"};

const int kRowTrack = ui::ROW_FIRST;      // 2
const int kRowStatus = ui::ROW_FIRST + 1; // 3
const int kRowBlock = ui::ROW_FIRST + 2;  // 4
const int kRowParams = ui::ROW_FIRST + 4; // 6..21
const int kParamRows = ui::ROW_LAST - kRowParams + 1;
const uint32_t kQuietMs = 600; // no bulk for this long: the dump is over

// Short names for a 32-column screen, by block id
const char *shortTitle(const seqtrak::BlockDef &b) {
  static const struct {
    const char *id, *title;
  } kTitles[] = {{"sound_name", "Name"},
                 {"sound_general", "General"},
                 {"sound_insertion_a", "Insertion A"},
                 {"sound_insertion_b", "Insertion B"},
                 {"sound_lfo", "LFO"},
                 {"sound_arpeggiator", "Arpeggiator"},
                 {"awm_element_osc", "Element %d osc/amp/pitch"},
                 {"awm_element_filter", "Element %d filter/EQ/LFO"},
                 {"dx_common", "DX common"},
                 {"dx_operator", "Operator %d"}};
  for (const auto &t : kTitles) {
    if (strcmp(t.id, b.id) == 0) {
      return t.title;
    }
  }
  return b.id;
}

class SoundPage : public Page {
public:
  const char *title() const override { return "SEQTRAK sound"; }

  void enter() override {
    hub::setListener(onByte);
    if (image_.part() != part_) {
      image_.reset(part_);
      buildViews();
    }
  }

  void exit() override { hub::setListener(nullptr); }

  static void onByte(uint8_t port, uint8_t b);

  void onUsbByte(uint8_t b) {
    if (!sysex_.feed(b)) {
      return;
    }
    if (sysex_.overflowed()) {
      overflow_++;
      return;
    }
    seqtrak::Message m = seqtrak::parse(sysex_.data(), sysex_.length());
    if (image_.absorb(m) && m.kind == seqtrak::Kind::Bulk) {
      lastBulkAt_ = millis();
    }
  }

  void update(const Keys &k) override {
    bool alt = k.held & KEY_ALT;
    bool edit = k.held & KEY_EDIT;
    if (reading_ && millis() - lastBulkAt_ > kQuietMs) {
      reading_ = false;
    }
    if (edit) {
      int d = k.rep(KEY_RIGHT) ? 1 : (k.rep(KEY_LEFT) ? -1 : 0);
      if (k.rep(KEY_UP)) {
        d = 10;
      } else if (k.rep(KEY_DOWN)) {
        d = -10;
      }
      if (d) {
        change(d);
      }
      return;
    }
    if (alt) {
      int d = k.rep(KEY_RIGHT) ? 1 : (k.rep(KEY_LEFT) ? -1 : 0);
      if (d) {
        part_ = (uint8_t)((part_ + seqtrak::NUM_TRACKS + d) %
                          seqtrak::NUM_TRACKS);
        image_.reset(part_);
        buildViews();
        ui::clear();
      }
      return;
    }
    if (k.hit(KEY_ENTER)) {
      read();
    }
    if (k.rep(KEY_RIGHT) || k.rep(KEY_LEFT)) {
      int d = k.rep(KEY_RIGHT) ? 1 : -1;
      view_ = (view_ + numViews_ + d) % numViews_;
      param_ = top_ = 0;
      ui::clear();
    }
    const seqtrak::BlockDef &b = *views_[view_].block;
    if (k.rep(KEY_UP) && param_ > 0) {
      param_--;
    }
    if (k.rep(KEY_DOWN) && param_ + 1 < b.numParams) {
      param_++;
    }
    if (param_ < top_) {
      top_ = param_;
    }
    if (param_ >= top_ + kParamRows) {
      top_ = param_ - kParamRows + 1;
    }
  }

  void draw() override {
    const View &v = views_[view_];
    const seqtrak::BlockDef &b = *v.block;
    char name[24];
    const seqtrak::BlockDef *nb = seqtrak::findBlock("sound_name");
    image_.format(*nb, 0, nb->params[0], name, sizeof(name));
    ui::row(kRowTrack, ui::ACCENT, ui::BG, " Track %d %-8s %s", part_ + 1,
            kTrackNames[part_],
            image_.received(*nb, 0) ? (name[0] ? name : "(empty)") : "-");
    if (!usb_device_mounted()) {
      ui::row(kRowStatus, ui::WARN, ui::BG, " No USB host (connect SEQTRAK)");
    } else {
      ui::row(kRowStatus,
              reading_ ? ui::INFO
                       : (image_.rejected() || overflow_ ? ui::WARN : ui::TEXT),
              ui::BG, " Blocks %d/%d  bad %d%s", image_.receivedCount(),
              image_.expectedCount(), image_.rejected() + overflow_,
              reading_ ? "  reading.." : "");
    }
    char title[32];
    snprintf(title, sizeof(title), shortTitle(b), v.index + 1);
    ui::row(kRowBlock, image_.received(b, v.index) ? ui::TEXT : ui::DIM,
            ui::BG, " %s %-24s %s", char_indicator_leftRight_s, title,
            image_.received(b, v.index) ? "" : "init");

    for (int r = 0; r < kParamRows; r++) {
      int i = top_ + r;
      if (i >= b.numParams) {
        ui::row(kRowParams + r, ui::TEXT, ui::BG, "%s", "");
        continue;
      }
      const seqtrak::ParamDef &p = b.params[i];
      // Insertion effect parameters: named by the current effect type
      const seqtrak::ParamDef *m = image_.meaning(b, v.index, p);
      char value[24];
      image_.format(b, v.index, p, value, sizeof(value));
      bool s = i == param_;
      chargfx_color_t fg = m ? ui::TEXT : ui::FAINT;
      char label[24];
      if (m) {
        snprintf(label, sizeof(label), "%s", m->name);
      } else {
        snprintf(label, sizeof(label), "(%s)", p.name);
      }
      // 14 columns of name, 16 of value: wave and effect names are long
      ui::row(kRowParams + r, s ? ui::BG : fg, s ? fg : ui::BG,
              " %-14.14s %16.16s", label, value);
    }
    ui::footer(char_key_enter_s " read  " char_key_edit_s "+" char_indicator_leftRight_s
               " send  ALT+" char_indicator_leftRight_s " track");
  }

private:
  struct View {
    const seqtrak::BlockDef *block;
    uint8_t index;
  };

  // Every block instance this track has, in table order
  void buildViews() {
    numViews_ = 0;
    for (int i = 0; i < seqtrak::kNumSoundBlocks; i++) {
      const seqtrak::BlockDef &b = seqtrak::kSoundBlocks[i];
      if (!(b.partMask & (1u << part_))) {
        continue;
      }
      for (uint8_t n = 0; n < b.instances; n++) {
        views_[numViews_++] = {&b, n};
      }
    }
    view_ = param_ = top_ = 0;
  }

  void read() {
    image_.reset(part_);
    overflow_ = 0;
    uint8_t msg[seqtrak::MAX_MESSAGE];
    size_t n = seqtrak::dumpRequest(msg, seqtrak::soundEditHeader(part_));
    usb_midi_write(msg, (uint32_t)n);
    reading_ = true;
    lastBulkAt_ = millis();
  }

  void change(int d) {
    const View &v = views_[view_];
    const seqtrak::ParamDef &p = v.block->params[param_];
    if (p.kind == seqtrak::ValueKind::String ||
        !image_.meaning(*v.block, v.index, p)) {
      return; // the name, or an effect parameter the type doesn't use
    }
    int32_t raw = image_.get(*v.block, v.index, p) + d;
    uint8_t msg[seqtrak::MAX_MESSAGE];
    size_t n = image_.set(*v.block, v.index, p, raw, msg);
    if (n) {
      usb_midi_write(msg, (uint32_t)n);
    }
  }

  seqtrak::SoundImage image_;
  seqtrak::Assembler sysex_;
  View views_[seqtrak::SOUND_IMAGE_SLOTS];
  int numViews_ = 0;
  int view_ = 0;
  int param_ = 0, top_ = 0;
  uint8_t part_ = 7; // SYNTH 1
  bool reading_ = false;
  uint32_t lastBulkAt_ = 0;
  int overflow_ = 0;

public:
  SoundPage() {
    image_.reset(part_);
    buildViews();
  }
};

SoundPage instance;

void SoundPage::onByte(uint8_t port, uint8_t b) {
  if (port == hub::USB) {
    instance.onUsbByte(b);
  }
}
} // namespace

Page &soundPage = instance;
