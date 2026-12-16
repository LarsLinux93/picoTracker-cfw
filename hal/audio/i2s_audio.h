/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * I2S output to the picoTracker DAC: 44.1 kHz, 16-bit stereo.
 *
 * Uses upstream's audio_i2s.pio (PIO0 SM0), DMA channel AUDIO_DMA and
 * DMA_IRQ_0, all from board/gpio.h. Requires clk_sys == 220.5 MHz
 * (platform_init()).
 *
 * The DAC has no control interface; output level is set by how many bits the
 * PIO program shifts the 16-bit sample down inside a 32-bit I2S slot
 * (see i2s_audio_set_level).
 */
#ifndef HAL_I2S_AUDIO_H_
#define HAL_I2S_AUDIO_H_

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define I2S_AUDIO_SAMPLE_RATE 44100u
// Frames per DMA buffer (two buffers, ping-pong). 256 frames = ~5.8 ms.
#define I2S_AUDIO_BUFFER_FRAMES 256u

// Pack one stereo frame in the layout the PIO program expects.
static inline uint32_t i2s_frame(int16_t left, int16_t right) {
  return ((uint32_t)(uint16_t)left << 16) | (uint16_t)right;
}

// Fill `count` frames. Called from the DMA IRQ: keep it short, no blocking.
typedef void (*i2s_audio_fill_cb)(uint32_t *frames, uint32_t count,
                                  void *user);

typedef enum {
  I2S_LEVEL_HP_DEFAULT = 0, // quietest, upstream default
  I2S_LEVEL_HP_HIGH = 1,
  I2S_LEVEL_LINE = 2, // loudest
} i2s_audio_level_t;

void i2s_audio_init(i2s_audio_fill_cb fill, void *user);
void i2s_audio_start(void);
void i2s_audio_stop(void);
// Can be changed while running.
void i2s_audio_set_level(i2s_audio_level_t level);
// Number of DMA buffers completed since start (for a "running" indicator).
uint32_t i2s_audio_buffers_played(void);

#ifdef __cplusplus
}
#endif

#endif
