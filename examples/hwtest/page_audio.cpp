// Audio test: test tone through the I2S DAC.
//   LEFT/RIGHT  pitch -/+ 1 semitone     UP/DOWN  volume +/- 2 dB
//   PLAY        tone on/off              ENTER    waveform
//   EDIT        channels (L+R / L / R)   ALT      DAC output level
#include "audio_engine.h"
#include "i2s_audio.h"
#include "pt/midi.h"
#include "pages.h"
#include "pt/ui.h"
#include <stdio.h>

using namespace pt;

namespace {

const int kMinNote = 24;  // C-1, 32.7 Hz
const int kMaxNote = 120; // C-9, 8.4 kHz
const int kMinDb = -60, kMaxDb = 0, kDbStep = 2;
const char *kLevelNames[] = {"Headphone (low)", "Headphone (high)", "Line"};

class AudioPage : public Page {
public:
  const char *title() const override { return "Audio"; }

  void enter() override {
    playing_ = true;
    apply();
  }

  void exit() override { audio_tone_set_enabled(false); }

  void update(const Keys &k) override {
    bool changed = true;
    if (k.rep(KEY_RIGHT) && note_ < kMaxNote) {
      note_++;
    } else if (k.rep(KEY_LEFT) && note_ > kMinNote) {
      note_--;
    } else if (k.rep(KEY_UP) && db_ < kMaxDb) {
      db_ += kDbStep;
    } else if (k.rep(KEY_DOWN) && db_ > kMinDb) {
      db_ -= kDbStep;
    } else if (k.hit(KEY_START)) {
      playing_ = !playing_;
    } else if (k.hit(KEY_ENTER)) {
      wave_ = (Waveform)((wave_ + 1) % WAVE_COUNT);
    } else if (k.hit(KEY_EDIT)) {
      ch_ = (Channels)((ch_ + 1) % CH_COUNT);
    } else if (k.hit(KEY_ALT)) {
      level_ = (level_ + 1) % 3;
      i2s_audio_set_level((i2s_audio_level_t)level_);
    } else {
      changed = false;
    }
    if (changed) {
      apply();
    }
  }

  void draw() override {
    int y = ui::ROW_FIRST + 1;
    char name[6];
    midi::noteName(note_, name);

    // Big status line
    if (playing_) {
      ui::row(y, ui::BG, ui::OK, " %s PLAYING", char_playback_play_s);
    } else {
      ui::row(y, ui::BG, ui::DIM, " %s STOPPED", char_playback_pause_s);
    }
    y += 2;

    ui::textf(1, y, ui::DIM, "Note");
    ui::textf(10, y, ui::ACCENT, "%-4s", name);
    ui::textf(16, y, ui::TEXT, "%9.2f Hz", (double)midi::noteHz(note_));
    y += 1;
    ui::bar(10, y, 20, note_ - kMinNote, kMaxNote - kMinNote, ui::INFO);
    y += 2;

    ui::textf(1, y, ui::DIM, "Volume");
    ui::textf(10, y, ui::ACCENT, "%3d dBFS", db_);
    ui::clearToEnd(18, y);
    y += 1;
    ui::bar(10, y, 20, db_ - kMinDb, kMaxDb - kMinDb, ui::OK);
    y += 2;

    ui::textf(1, y, ui::DIM, "Wave");
    ui::textf(10, y, ui::TEXT, "%-12s", waveform_name(wave_));
    y += 1;
    ui::textf(1, y, ui::DIM, "Output");
    ui::textf(10, y, ui::TEXT, "%-12s", channels_name(ch_));
    y += 1;
    ui::textf(1, y, ui::DIM, "DAC lvl");
    ui::textf(10, y, ui::TEXT, "%-17s", kLevelNames[level_]);
    y += 2;

    ui::textf(1, y, ui::FAINT, "I2S 44.1kHz  buffers %-8lu",
              (unsigned long)i2s_audio_buffers_played());

    ui::row(ui::ROW_LAST, ui::DIM, ui::BG,
            " ENT wave  EDIT L/R  ALT level");
    ui::footer(" " char_key_left_s char_key_right_s " pitch " char_key_up_s
               char_key_down_s " vol PLAY on/off");
  }

private:
  void apply() {
    audio_tone_set_note(note_);
    audio_tone_set_volume_db(db_);
    audio_tone_set_waveform(wave_);
    audio_tone_set_channels(ch_);
    audio_tone_set_enabled(playing_);
  }

  int note_ = 69; // A-4
  int db_ = -12;
  Waveform wave_ = WAVE_SINE;
  Channels ch_ = CH_BOTH;
  int level_ = 0;
  bool playing_ = true;
};

AudioPage instance;
} // namespace

Page &audioPage = instance;
