/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Copyright (c) 2024 xiphonics, inc. (PIO/DMA setup and level patching from
 * upstream picoTrackerAudioDriver.cpp)
 */
#include "i2s_audio.h"
#include "audio_i2s.pio.h"
#include "board/gpio.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/gpio.h"
#include "hardware/irq.h"
#include "hardware/pio.h"
#include <string.h>

static uint32_t buffers[2][I2S_AUDIO_BUFFER_FRAMES];
static volatile int playing_idx;
static volatile bool running;
static volatile uint32_t played;
static i2s_audio_fill_cb fill_cb;
static void *fill_user;
static uint pio_offset;

// The program is copied to RAM and loaded from there so that the level
// immediates can be patched in PIO instruction memory later.
static uint16_t program_instructions[sizeof(audio_i2s_program_instructions) /
                                     sizeof(uint16_t)];
static struct pio_program program = {
    .instructions = program_instructions,
    .length = sizeof(program_instructions) / sizeof(uint16_t),
    .origin = -1,
    .pio_version = 0,
#if PICO_PIO_VERSION > 0
    .used_gpio_ranges = 0x0,
#endif
};

static void fill(int idx) {
  if (fill_cb) {
    fill_cb(buffers[idx], I2S_AUDIO_BUFFER_FRAMES, fill_user);
  } else {
    memset(buffers[idx], 0, sizeof(buffers[idx]));
  }
}

static void __isr __time_critical_func(dma_irq_handler)(void) {
  if (!dma_irqn_get_channel_status(AUDIO_DMA_IRQ, AUDIO_DMA)) {
    return;
  }
  dma_irqn_acknowledge_channel(AUDIO_DMA_IRQ, AUDIO_DMA);
  played++;
  if (!running) {
    return;
  }
  // Start the buffer that was filled last time, then refill the one that
  // just finished. A full buffer period (~5.8 ms) is available for the fill.
  int finished = playing_idx;
  int next = finished ^ 1;
  playing_idx = next;
  dma_channel_transfer_from_buffer_now(AUDIO_DMA, buffers[next],
                                       I2S_AUDIO_BUFFER_FRAMES);
  fill(finished);
}

// SET Y,<value> encodings for instruction slots 3/21 (side 0b11) and 9/15
// (side 0b01) of audio_i2s.pio.
static inline uint16_t set_y_side11(uint8_t v) {
  return (uint16_t)(0xf840u | (v & 0x1fu));
}
static inline uint16_t set_y_side01(uint8_t v) {
  return (uint16_t)(0xe840u | (v & 0x1fu));
}

void i2s_audio_set_level(i2s_audio_level_t level) {
  uint8_t offset_count, backfill_count;
  switch (level) {
  case I2S_LEVEL_HP_HIGH:
    offset_count = 3;
    backfill_count = 10;
    break;
  case I2S_LEVEL_LINE:
    offset_count = 0;
    backfill_count = 13;
    break;
  case I2S_LEVEL_HP_DEFAULT:
  default:
    offset_count = 6;
    backfill_count = 7;
    break;
  }
  AUDIO_PIO->instr_mem[pio_offset + 3u] = set_y_side11(backfill_count);
  AUDIO_PIO->instr_mem[pio_offset + 9u] = set_y_side01(offset_count);
  AUDIO_PIO->instr_mem[pio_offset + 15u] = set_y_side01(backfill_count);
  AUDIO_PIO->instr_mem[pio_offset + 21u] = set_y_side11(offset_count);
}

void i2s_audio_init(i2s_audio_fill_cb fill_fn, void *user) {
  fill_cb = fill_fn;
  fill_user = user;

  pio_gpio_init(AUDIO_PIO, AUDIO_SDATA);
  pio_gpio_init(AUDIO_PIO, AUDIO_BCLK);
  pio_gpio_init(AUDIO_PIO, AUDIO_LRCLK);

  pio_sm_claim(AUDIO_PIO, AUDIO_SM);
  memcpy(program_instructions, audio_i2s_program_instructions,
         sizeof(program_instructions));
  pio_offset = pio_add_program(AUDIO_PIO, &program);
  audio_i2s_program_init(AUDIO_PIO, AUDIO_SM, pio_offset, AUDIO_SDATA,
                         AUDIO_BCLK);
  i2s_audio_set_level(I2S_LEVEL_HP_DEFAULT);

  // PIO clock: 2 PIO cycles per bit, 64 bits per frame (2 x 32-bit slots).
  // divider (8.8 fixed point) = sys_clk * 256 / (44100 * 64 * 2)
  //                           = sys_clk * 2 / 44100  -> 10000 at 220.5 MHz.
  uint32_t divider = clock_get_hz(clk_sys) * 2 / I2S_AUDIO_SAMPLE_RATE;
  pio_sm_set_clkdiv_int_frac(AUDIO_PIO, AUDIO_SM, divider >> 8u,
                             divider & 0xffu);

  dma_channel_claim(AUDIO_DMA);
  dma_channel_config cfg = dma_channel_get_default_config(AUDIO_DMA);
  channel_config_set_dreq(&cfg, pio_get_dreq(AUDIO_PIO, AUDIO_SM, true));
  channel_config_set_transfer_data_size(&cfg, DMA_SIZE_32);
  channel_config_set_read_increment(&cfg, true);
  dma_channel_configure(AUDIO_DMA, &cfg, &AUDIO_PIO->txf[AUDIO_SM], NULL, 0,
                        false);

  irq_set_exclusive_handler(DMA_IRQ_0 + AUDIO_DMA_IRQ, dma_irq_handler);
  dma_irqn_set_channel_enabled(AUDIO_DMA_IRQ, AUDIO_DMA, true);
  irq_set_enabled(DMA_IRQ_0 + AUDIO_DMA_IRQ, true);
  pio_sm_set_enabled(AUDIO_PIO, AUDIO_SM, true);
}

void i2s_audio_start(void) {
  if (running) {
    return;
  }
  fill(0);
  fill(1);
  playing_idx = 0;
  played = 0;
  running = true;
  dma_channel_transfer_from_buffer_now(AUDIO_DMA, buffers[0],
                                       I2S_AUDIO_BUFFER_FRAMES);
}

void i2s_audio_stop(void) {
  // The IRQ stops re-arming; the PIO then idles on an empty FIFO.
  running = false;
}

uint32_t i2s_audio_buffers_played(void) { return played; }
