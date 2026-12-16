// picoTracker custom firmware - entry point and page switching.
//
// Global keys:
//   NAV+LEFT              back to the menu (hold 1 s on the buttons test)
// USB serial (CDC) commands, handy during development:
//   b  reboot into the USB bootloader     r  reboot
#include "audio_engine.h"
#include "board/platform.h"
#include "chargfx.h"
#include "keys.h"
#include "midi_uart.h"
#include "page.h"
#include "ui.h"
#include "usb_device.h"
#include <stdio.h>

static KeyReader keyReader;
static Page *current = nullptr;
static Page *pending = nullptr;

namespace app {
void open(Page *page) { pending = page; }
void back() { pending = &menuPage; }
} // namespace app

static void switch_page() {
  if (current) {
    current->exit();
  }
  current = pending;
  pending = nullptr;
  ui::clear();
  keyReader.swallow(); // don't let the key that opened the page leak in
  printf("page: %s\n", current->title());
  current->enter();
}

static void discard_midi_input() {
  uint8_t b, packet[4];
  while (midi_uart_read_byte(&b)) {
  }
  while (usb_midi_read_packet(packet)) {
  }
}

static void poll_cdc() {
  uint8_t buf[16];
  uint32_t n = usb_cdc_read(buf, sizeof(buf));
  for (uint32_t i = 0; i < n; i++) {
    if (buf[i] == 'b') {
      usb_cdc_write("rebooting into USB bootloader\r\n");
      usb_device_task();
      sleep_ms(20);
      platform_bootloader();
    } else if (buf[i] == 'r') {
      platform_reboot();
    }
  }
}

int main() {
  platform_init();
  midi_uart_init();
  audio_engine_init();

  chargfx_init();
  ui::clear();
  platform_brightness(220);

  usb_device_init();
  printf("picoTracker-cfw booted\n");

  app::open(&menuPage);

  uint32_t next_draw = 0;
  uint32_t back_held_since = 0;

  while (true) {
    usb_device_task();
    poll_cdc();

    if (pending) {
      switch_page();
      next_draw = 0;
    }

    uint32_t now = millis();
    keyReader.update(now);
    const Keys &keys = keyReader.keys();

    // NAV+LEFT: back to the menu
    if (current != &menuPage) {
      bool combo = keys.down(KEY_NAV | KEY_LEFT);
      if (current->longBack()) {
        if (!combo) {
          back_held_since = 0;
        } else if (back_held_since == 0) {
          back_held_since = now;
        } else if (now - back_held_since >= 1000) {
          back_held_since = 0;
          app::back();
          continue;
        }
      } else if (combo && (keys.hit(KEY_NAV) || keys.hit(KEY_LEFT))) {
        app::back();
        continue;
      }
    }

    current->update(keys);
    if (!current->usesMidi()) {
      discard_midi_input();
    }

    if ((int32_t)(now - next_draw) >= 0) {
      next_draw = now + 33;
      if (!current->ownsDisplay()) {
        ui::header(current->title());
      }
      current->draw();
      if (!current->ownsDisplay()) {
        ui::flush();
      }
    }
  }
}
