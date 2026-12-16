/*
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include "usb_device.h"
#include "tusb.h"
#include <string.h>

void usb_device_init(void) { tud_init(0); }

void usb_device_task(void) { tud_task(); }

bool usb_device_mounted(void) { return tud_mounted(); }

bool usb_midi_write(const uint8_t *msg, uint32_t len) {
  if (!tud_midi_mounted()) {
    return false;
  }
  return tud_midi_stream_write(0, msg, len) == len;
}

uint32_t usb_midi_read(uint8_t *buf, uint32_t max) {
  if (!tud_midi_mounted() || !tud_midi_available()) {
    return 0;
  }
  return tud_midi_stream_read(buf, max);
}

bool usb_midi_read_packet(uint8_t packet[4]) {
  if (!tud_midi_mounted()) {
    return false;
  }
  return tud_midi_packet_read(packet);
}

bool usb_midi_write_packet(const uint8_t packet[4]) {
  if (!tud_midi_mounted()) {
    return false;
  }
  return tud_midi_packet_write(packet);
}

bool usb_cdc_connected(void) { return tud_cdc_connected(); }

void usb_cdc_write(const char *s) {
  if (!tud_cdc_connected()) {
    return;
  }
  uint32_t len = strlen(s);
  while (len) {
    uint32_t n = tud_cdc_write(s, len);
    if (n == 0) {
      // TX FIFO full: drop the rest rather than block the main loop.
      break;
    }
    s += n;
    len -= n;
  }
  tud_cdc_write_flush();
}

uint32_t usb_cdc_read(uint8_t *buf, uint32_t max) {
  if (!tud_cdc_available()) {
    return 0;
  }
  return tud_cdc_read(buf, max);
}
