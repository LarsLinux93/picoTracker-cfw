/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * USB device: composite CDC (serial) + MIDI, descriptors from upstream
 * (usb_descriptors.c, tusb_config.h). Call usb_device_task() often (every
 * main-loop pass, at least every ~1 ms) to service TinyUSB.
 */
#ifndef HAL_USB_DEVICE_H_
#define HAL_USB_DEVICE_H_

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void usb_device_init(void);
void usb_device_task(void);
bool usb_device_mounted(void);

// --- USB MIDI (cable 0) ---
// Write a complete MIDI message (status + data bytes).
bool usb_midi_write(const uint8_t *msg, uint32_t len);
// Read raw bytes from the MIDI stream. Returns number of bytes read.
uint32_t usb_midi_read(uint8_t *buf, uint32_t max);
// Raw 4-byte USB-MIDI event packets (cable/CIN + up to 3 MIDI bytes).
// Use these for byte-exact MIDI thru; don't mix with usb_midi_read().
bool usb_midi_read_packet(uint8_t packet[4]);
bool usb_midi_write_packet(const uint8_t packet[4]);

// --- USB CDC serial ---
// True if a host terminal has the port open (DTR asserted).
bool usb_cdc_connected(void);
void usb_cdc_write(const char *s);
uint32_t usb_cdc_read(uint8_t *buf, uint32_t max);

#ifdef __cplusplus
}
#endif

#endif
