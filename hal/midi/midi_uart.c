/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Copyright (c) 2024 xiphonics, inc. (IRQ handling from upstream
 * picoTrackerMidiInDevice.cpp)
 */
#include "midi_uart.h"
#include "board/gpio.h"
#include "hardware/irq.h"
#include "hardware/sync.h"
#include "hardware/uart.h"

// Single-producer (IRQ) / single-consumer (main loop) ring buffer.
#define RX_SIZE 256u // power of two
static volatile uint8_t rx_buf[RX_SIZE];
static volatile uint32_t rx_head; // written by IRQ
static volatile uint32_t rx_tail; // written by reader
static volatile uint32_t rx_overflows;

static void __isr midi_uart_irq_handler(void) {
  while (uart_is_readable(MIDI_UART)) {
    uint8_t b = (uint8_t)uart_getc(MIDI_UART);
    uint32_t head = rx_head;
    if (head - rx_tail < RX_SIZE) {
      rx_buf[head & (RX_SIZE - 1)] = b;
      __dmb();
      rx_head = head + 1;
    } else {
      rx_overflows++;
    }
  }
}

void midi_uart_init(void) {
  while (uart_is_readable(MIDI_UART)) {
    uart_getc(MIDI_UART);
  }
  rx_head = rx_tail = 0;
  irq_set_exclusive_handler(MIDI_UART_IRQ, midi_uart_irq_handler);
  irq_set_enabled(MIDI_UART_IRQ, true);
  uart_set_irq_enables(MIDI_UART, true, false);
}

void midi_uart_write(const uint8_t *data, uint32_t len) {
  uart_write_blocking(MIDI_UART, data, len);
}

bool midi_uart_read_byte(uint8_t *out) {
  uint32_t tail = rx_tail;
  if (tail == rx_head) {
    return false;
  }
  __dmb();
  *out = rx_buf[tail & (RX_SIZE - 1)];
  rx_tail = tail + 1;
  return true;
}

uint32_t midi_uart_overflows(void) { return rx_overflows; }
