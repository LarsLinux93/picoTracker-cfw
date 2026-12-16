/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Copyright (c) 2024 xiphonics, inc. (original platform.cpp)
 *
 * Board bring-up for picoTracker. Clock tree, pin setup and peripheral
 * parameters are taken unchanged from upstream picoTracker firmware.
 */
#include "board/platform.h"
#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "hardware/pll.h"
#include "hardware/pwm.h"
#include "hardware/spi.h"
#include "hardware/uart.h"
#include "hardware/watchdog.h"
#include "pico/bootrom.h"
#include <stdio.h>

static void clocks_init_picotracker(void) {
  // clk_usb has to be 48MHz, clk_peri will be 96MHz.
  // PLL_USB -> 96MHz
  pll_init(pll_usb, 1, 1536 * MHZ, 4, 4);
  clock_configure(clk_usb, 0, CLOCKS_CLK_USB_CTRL_AUXSRC_VALUE_CLKSRC_PLL_USB,
                  96 * MHZ, 48 * MHZ);
  // Run clk_sys from PLL_USB while PLL_SYS is reconfigured
  clock_configure(clk_sys, CLOCKS_CLK_SYS_CTRL_SRC_VALUE_CLKSRC_CLK_SYS_AUX,
                  CLOCKS_CLK_SYS_CTRL_AUXSRC_VALUE_CLKSRC_PLL_USB, 96 * MHZ,
                  96 * MHZ);
  clock_configure(clk_peri, 0, CLOCKS_CLK_PERI_CTRL_AUXSRC_VALUE_CLKSRC_PLL_USB,
                  96 * MHZ, 96 * MHZ);

  // 220.5 MHz: REFDIV 2, VCO 882 MHz, PD1 4, PD2 1. Exactly 5000 x 44.1kHz,
  // which gives the I2S PIO an integer clock divider.
  pll_init(pll_sys, 2, 882 * MHZ, 4, 1);
  clock_configure(clk_sys, CLOCKS_CLK_SYS_CTRL_SRC_VALUE_CLKSRC_CLK_SYS_AUX,
                  CLOCKS_CLK_SYS_CTRL_AUXSRC_VALUE_CLKSRC_PLL_SYS,
                  PLATFORM_SYS_CLK_HZ, PLATFORM_SYS_CLK_HZ);
}

static void input_pin_init(uint pin) {
  gpio_init(pin);
  gpio_set_dir(pin, GPIO_IN);
  gpio_pull_up(pin);
}

void platform_init(void) {
  clocks_init_picotracker();

  // stdio (debug UART) only after clk_peri is final
  stdio_init_all();

  // --- Display (SPI1) ---
  spi_init(DISPLAY_SPI, 500 * 1000);
  int baudrate = spi_set_baudrate(DISPLAY_SPI, 75000 * 1000);
  printf("PLATFORM: display SPI baudrate %d\n", baudrate);
  gpio_set_function(DISPLAY_SCK, GPIO_FUNC_SPI);
  gpio_set_function(DISPLAY_MOSI, GPIO_FUNC_SPI);

  // Backlight PWM, 8-bit
  gpio_set_function(DISPLAY_PWM, GPIO_FUNC_PWM);
  uint slice_num = pwm_gpio_to_slice_num(DISPLAY_PWM);
  pwm_set_clkdiv(slice_num, 220.5f * KHZ);
  pwm_set_wrap(slice_num, 255);
  pwm_set_chan_level(slice_num, PWM_CHAN_B, 256);
  pwm_set_enabled(slice_num, true);

  gpio_init(DISPLAY_CS);
  gpio_set_dir(DISPLAY_CS, GPIO_OUT);
  gpio_put(DISPLAY_CS, 0);

  gpio_init(DISPLAY_RESET); // active low
  gpio_set_dir(DISPLAY_RESET, GPIO_OUT);
  gpio_put(DISPLAY_RESET, 1);

  gpio_init(DISPLAY_DC); // high = data, low = command
  gpio_set_dir(DISPLAY_DC, GPIO_OUT);
  gpio_put(DISPLAY_DC, 0);

  // --- TRS MIDI (UART0) ---
  gpio_set_function(MIDI_OUT_PIN, GPIO_FUNC_UART);
  gpio_set_function(MIDI_IN_PIN, GPIO_FUNC_UART);
  uart_set_hw_flow(MIDI_UART, false, false);
  baudrate = uart_init(MIDI_UART, MIDI_BAUD_RATE);
  uart_set_format(MIDI_UART, 8, 1, UART_PARITY_NONE);
  uart_set_translate_crlf(MIDI_UART, false);
  // FIFOs stay enabled (uart_init turns them on). Upstream calls
  // uart_set_fifo_enabled(false) *before* uart_init, so it has no effect there
  // either; the RX IRQ handles both the level and the timeout interrupt.
  printf("PLATFORM: MIDI UART baudrate %d\n", baudrate);

  // --- Buttons (active low, internal pull-ups) ---
  input_pin_init(INPUT_LEFT);
  input_pin_init(INPUT_DOWN);
  input_pin_init(INPUT_RIGHT);
  input_pin_init(INPUT_UP);
  input_pin_init(INPUT_ALT);
  input_pin_init(INPUT_EDIT);
  input_pin_init(INPUT_ENTER);
  input_pin_init(INPUT_NAV);
  input_pin_init(INPUT_PLAY);
}

void platform_brightness(uint8_t value) {
  pwm_set_gpio_level(DISPLAY_PWM, value);
}

void platform_reboot(void) { watchdog_reboot(0, 0, 0); }

void platform_bootloader(void) { reset_usb_boot(0, 0); }

uint32_t millis(void) { return to_ms_since_boot(get_absolute_time()); }
uint32_t micros(void) { return (uint32_t)to_us_since_boot(get_absolute_time()); }
