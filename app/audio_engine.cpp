#include "audio_engine.h"
#include "i2s_audio.h"
#include <math.h>
#include <stdio.h>

// 1024-entry sine table, full scale
static const int kTableBits = 10;
static int16_t sine_table[1 << kTableBits];

// Shared with the DMA IRQ (single writer each side)
static volatile uint32_t phase_inc;
static volatile int32_t target_gain; // Q16, 65536 = 0 dBFS
static volatile Waveform waveform = WAVE_SINE;
static volatile Channels channels = CH_BOTH;
static volatile bool enabled;

static uint32_t phase;
static int32_t gain; // current, ramps toward target_gain

static inline int32_t oscillator(uint32_t p, Waveform w) {
  switch (w) {
  case WAVE_TRIANGLE: {
    // 0..2^32 -> -32767..32767..-32767
    int32_t t = (int32_t)(p >> 15); // 0..131071
    return (t < 65536 ? t : 131071 - t) - 32767;
  }
  case WAVE_SAW:
    return (int32_t)(p >> 16) - 32768;
  case WAVE_SQUARE:
    return (p & 0x80000000u) ? 24000 : -24000; // ~same loudness as sine
  case WAVE_SINE:
  default:
    return sine_table[p >> (32 - kTableBits)];
  }
}

static void fill(uint32_t *frames, uint32_t count, void *) {
  uint32_t inc = phase_inc;
  int32_t target = enabled ? target_gain : 0;
  Waveform w = waveform;
  Channels ch = channels;
  for (uint32_t i = 0; i < count; i++) {
    // ~3 ms one-pole ramp: no clicks on volume / on-off changes
    int32_t diff = target - gain;
    gain = (diff > -128 && diff < 128) ? target : gain + diff / 128;
    if (gain == 0 && target == 0) {
      frames[i] = 0;
      continue;
    }
    int32_t s = (oscillator(phase, w) * (gain >> 1)) >> 15;
    phase += inc;
    int16_t v = (int16_t)(s > 32767 ? 32767 : (s < -32768 ? -32768 : s));
    frames[i] = i2s_frame(ch == CH_RIGHT ? 0 : v, ch == CH_LEFT ? 0 : v);
  }
}

void audio_engine_init() {
  for (int i = 0; i < (1 << kTableBits); i++) {
    sine_table[i] =
        (int16_t)(32767.0f * sinf(2.0f * (float)M_PI * i / (1 << kTableBits)));
  }
  audio_tone_set_note(69);
  audio_tone_set_volume_db(-12);
  i2s_audio_init(fill, nullptr);
  i2s_audio_start();
}

void audio_tone_set_enabled(bool on) { enabled = on; }

float midi_note_hz(int note) {
  return 440.0f * powf(2.0f, (note - 69) / 12.0f);
}

void audio_tone_set_note(int note) {
  float hz = midi_note_hz(note);
  phase_inc = (uint32_t)(hz / I2S_AUDIO_SAMPLE_RATE * 4294967296.0f);
}

void audio_tone_set_volume_db(int db) {
  if (db > 0) {
    db = 0;
  }
  target_gain = (int32_t)(65536.0f * powf(10.0f, db / 20.0f));
}

void audio_tone_set_waveform(Waveform w) { waveform = w; }
void audio_tone_set_channels(Channels c) { channels = c; }

const char *waveform_name(Waveform w) {
  static const char *names[] = {"Sine", "Triangle", "Saw", "Square"};
  return names[w];
}

const char *channels_name(Channels c) {
  static const char *names[] = {"Left+Right", "Left only", "Right only"};
  return names[c];
}

void midi_note_name(int note, char *out) {
  static const char *names[] = {"C-", "C#", "D-", "D#", "E-", "F-",
                                "F#", "G-", "G#", "A-", "A#", "B-"};
  note = note < 0 ? 0 : (note > 127 ? 127 : note);
  snprintf(out, 6, "%s%d", names[note % 12], note / 12 - 1);
}
