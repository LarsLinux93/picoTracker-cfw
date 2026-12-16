/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * TRS MIDI on UART0 (GP0 out, GP1 in, 31250 baud). platform_init() sets up
 * the UART; midi_uart_init() adds the interrupt-driven receive queue.
 */
#ifndef HAL_MIDI_UART_H_
#define HAL_MIDI_UART_H_

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void midi_uart_init(void);
// Blocking write of raw bytes (a 3-byte message takes ~1 ms at 31250 baud).
void midi_uart_write(const uint8_t *data, uint32_t len);
// Pop one received byte. Returns false if none waiting.
bool midi_uart_read_byte(uint8_t *out);
// Bytes dropped because the receive queue was full.
uint32_t midi_uart_overflows(void);

#ifdef __cplusplus
}
#endif

#endif
