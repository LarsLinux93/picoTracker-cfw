// Test-tone generator feeding the I2S DAC. The I2S stream runs all the time;
// the tone is silent until enabled.
#pragma once
#include <stdint.h>

enum Waveform { WAVE_SINE, WAVE_TRIANGLE, WAVE_SAW, WAVE_SQUARE, WAVE_COUNT };
enum Channels { CH_BOTH, CH_LEFT, CH_RIGHT, CH_COUNT };

void audio_engine_init();
void audio_tone_set_enabled(bool on);
void audio_tone_set_note(int midi_note); // 69 = A4 = 440 Hz
void audio_tone_set_volume_db(int db);   // <= 0 dBFS; volume is ramped
void audio_tone_set_waveform(Waveform w);
void audio_tone_set_channels(Channels c);

float midi_note_hz(int midi_note);
const char *waveform_name(Waveform w);
const char *channels_name(Channels c);
// "C-4", "F#2"... into out (>= 6 chars)
void midi_note_name(int midi_note, char *out);
