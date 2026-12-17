#include "pt/app.h"
#include "board/platform.h"
#include "chargfx.h"
#include "midi_uart.h"
#include "pt/keys.h"
#include "pt/ui.h"
#include "usb_device.h"
#include <stdio.h>

namespace pt {

namespace {
AppConfig config;
KeyReader keyReader;
Page *home = nullptr;
Page *current = nullptr;
Page *pending = nullptr;
void (*backgroundTask)() = nullptr;

void switchPage() {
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

void discardMidiInput() {
  uint8_t b, packet[4];
  while (midi_uart_read_byte(&b)) {
  }
  while (usb_midi_read_packet(packet)) {
  }
}

void pollSerialCommands() {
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
} // namespace

void init(const AppConfig &cfg) {
  config = cfg;
  platform_init();
  midi_uart_init();
  chargfx_init();
  ui::clear();
  platform_brightness(config.brightness);
  usb_device_init();
}

void open(Page &page) { pending = &page; }
void back() { pending = home; }
void setBackgroundTask(void (*task)()) { backgroundTask = task; }

void run(Page &homePage) {
  home = &homePage;
  pending = home;
  uint32_t next_draw = 0;
  uint32_t back_held_since = 0;

  while (true) {
    usb_device_task();
    if (config.serialCommands) {
      pollSerialCommands();
    }
    if (backgroundTask) {
      backgroundTask();
    }

    if (pending) {
      switchPage();
      next_draw = 0;
    }

    uint32_t now = millis();
    keyReader.update(now);
    const Keys &keys = keyReader.keys();

    // NAV+LEFT: back to the home page
    if (current != home) {
      bool combo = keys.down(KEY_NAV | KEY_LEFT);
      if (current->longBack()) {
        if (!combo) {
          back_held_since = 0;
        } else if (back_held_since == 0) {
          back_held_since = now;
        } else if (now - back_held_since >= 1000) {
          back_held_since = 0;
          back();
          continue;
        }
      } else if (combo && (keys.hit(KEY_NAV) || keys.hit(KEY_LEFT))) {
        back();
        continue;
      }
    }

    current->update(keys);
    if (config.discardUnusedMidi && !current->usesMidi()) {
      discardMidiInput();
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

} // namespace pt
