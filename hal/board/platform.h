/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Board bring-up for picoTracker (RP2040 "pico" edition).
 * Ported from upstream Adapters/picoTracker/platform/platform.{h,cpp}.
 */
#ifndef HAL_PLATFORM_H_
#define HAL_PLATFORM_H_

#include "board/gpio.h"
#include "pico/stdlib.h"
#include <stdint.h>

// clk_sys after platform_init(). 220.5 MHz divides evenly into the 44.1 kHz
// I2S bit clock, so the audio driver depends on this value.
#define PLATFORM_SYS_CLK_HZ 220500000u

#ifdef __cplusplus
extern "C" {
#endif

// Clocks, stdio (debug UART1 on GP24/25), display SPI + backlight PWM,
// MIDI UART and button GPIOs. Call once, first thing in main().
void platform_init(void);

// Backlight level 0..255.
void platform_brightness(uint8_t value);

void platform_reboot(void);
// Reboot into the RP2040 USB bootloader (UF2 drive).
void platform_bootloader(void);

#ifdef __cplusplus
}

// C++ linkage on purpose: the vendored SDIO driver and SdFat config declare
// these without extern "C".
uint32_t millis(void);
uint32_t micros(void);
#endif

#endif
