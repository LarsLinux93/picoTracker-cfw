# picoTracker-cfw

Skeleton for custom firmware on the **picoTracker** ("pico" edition, RP2040).
The hardware layer is taken from the official firmware,
[xiphonics/picoTracker](https://github.com/xiphonics/picoTracker), at the commit
in [hal/UPSTREAM_COMMIT](hal/UPSTREAM_COMMIT).

## Layout

```
CMakeLists.txt         top level: SDK import, hal, main firmware
app/                   main firmware: hardware test menu
  main.cpp               entry point, page switching, global keys
  keys.*                 debounced keys, edges, auto-repeat
  ui.*                   text UI helpers (rows, boxes, bars, header/footer)
  page.h                 Page interface; one page_*.cpp per screen
  audio_engine.*         test-tone generator on top of hal/audio
hal/                   hardware layer -> link `pt_hal`
  board/gpio.h           pin map (upstream, unchanged)
  board/platform.*       clocks (220.5 MHz), SPI/PWM/UART/button init
  display/               ILI9341/ST7789 driver + 32x24 char-cell renderer (upstream),
                         glyphs.h: codes of the font's special characters
  input/                 scanKeys() -> KEYPAD_BITS bitmask
  audio/                 I2S out via PIO + DMA ping-pong, 44.1 kHz stereo
  midi/                  TRS MIDI: UART0, IRQ receive ring buffer
  usb/                   TinyUSB composite CDC + MIDI (upstream descriptors)
  sdcard/                4-bit SDIO driver via PIO1 (upstream) for SdFat
  common/hal_trace.h     stand-in for upstream Trace:: logging
lib/SdFat/             SdFat 2.3.1 sources as vendored by upstream (FAT + exFAT)
```

## Hardware summary (from `hal/board/gpio.h`)

| Block | Peripheral | Pins |
|---|---|---|
| LCD 320x240 (ST7789 or ILI9341) | SPI1 @ 48 MHz | CS 20, DC 21, RST 22, SCK 26, MOSI 27, backlight PWM 23 |
| Buttons (active low) | GPIO + pull-ups | LEFT 8, DOWN 9, RIGHT 10, UP 11, ALT 12, EDIT 13, ENTER 14, NAV 15, PLAY 16 |
| Audio DAC (I2S, no control bus) | PIO0 SM0, DMA ch0, DMA_IRQ_0 | DATA 17, BCLK 18, LRCLK 19 |
| microSD (4-bit SDIO) | PIO1 SM0/1, DMA ch4/5, DMA_IRQ_1 | CLK 2, CMD 3, D0-D3 4-7 |
| TRS MIDI | UART0 @ 31250 | OUT 0, IN 1 |
| Debug serial (stdio) | UART1 @ 115200 | TX 24, RX 25 |
| USB | CDC serial + MIDI | - |

`clk_sys` is 220.5 MHz (exactly 5000 x 44.1 kHz) and `clk_peri`/`clk_usb`
come from PLL_USB. The audio clock divider depends on this, so keep
`platform_init()` as the first call in `main()`.

The LCD controller is chosen at configure time. Current boards use ST7789
(the default); for older ILI9341 builds pass `-DPT_LCD=LCD_ILI9341`.

## Build

Uses the Raspberry Pi Pico VS Code extension toolchain (SDK 2.3.1). From VS
Code use **Compile Project**. From a terminal:

```sh
export PICO_SDK_PATH=~/.pico-sdk/sdk/2.3.1
export PATH=~/.pico-sdk/toolchain/13_2_Rel1/bin:~/.pico-sdk/cmake/v4.3.4/bin:~/.pico-sdk/ninja/v1.13.2:$PATH
cmake -S . -B build -G Ninja
ninja -C build
```

Output: `build/picoTracker-cfw.uf2` (also the target of the VS Code
Run/Debug buttons).

To flash, put the device in bootloader mode and copy the `.uf2` to the
`RPI-RP2` drive, or run `picotool load -x build/picoTracker-cfw.uf2`.
To get into bootloader mode:
- from the menu: **Firmware update**, then ENTER
- from a terminal: type `b` on the USB serial port
- otherwise: hold BOOTSEL while plugging in USB (needed only for the first flash)

## Hardware test menu (`app/`)

UP/DOWN selects, ENTER (or RIGHT) opens. **NAV+LEFT** goes back to the menu
from any page. On the Buttons page, where every key is under test, hold
NAV+LEFT for 1 s instead.
The title bar shows `USB` while a host has the device mounted.

| Page | What it does | Keys |
|---|---|---|
| Screen | Full-screen red, green, blue, white, black, grey, cyan, magenta, yellow, then RGB/grey gradients, a grid with edge and corner markers, a checkerboard, and the 16 UI palette colours | LEFT/RIGHT (or UP/DOWN) previous/next, PLAY auto-cycle (1.5 s each) |
| Buttons | Keys drawn in their physical layout. Held keys light up and tested keys turn green, with a count of keys tested so far. Also shows held key names and the raw bitmask | hold NAV+LEFT to leave |
| Audio | Test tone with note name, frequency and a volume bar | LEFT/RIGHT pitch +/-1 semitone, UP/DOWN volume +/-2 dB (-60..0 dBFS), PLAY on/off, ENTER waveform, EDIT L+R / L / R, ALT DAC level |
| MIDI USB | Monitor for USB-MIDI: decoded log, in/out counts, clock BPM | PLAY thru on/off, ENTER test note C-4, EDIT clear log |
| MIDI Serial | The same for TRS MIDI (UART0) | as above |
| SD Card | Polls for a card every second. Shows type, capacity, maker, serial number, format and the first root entries | ENTER count free space, EDIT reload |
| Firmware update | Reboots into the USB bootloader | ENTER confirm |

MIDI thru echoes everything a port receives back out of the same port,
byte for byte (SysEx and realtime included). Incoming lines in the log are
white and messages you send are yellow. Clock and active sensing are counted
rather than logged.

The debug UART (GP24, 115200 baud) logs page changes and SD events. On the
USB serial port, `b` reboots into the bootloader and `r` reboots.
Serial monitor on macOS: `screen /dev/tty.usbmodem* 115200`.

## Using the HAL in new code

Link `pt_hal`, and keep stdio on UART since USB belongs to the HAL's CDC + MIDI
device:

```cmake
add_executable(myapp main.cpp)
target_link_libraries(myapp pt_hal)
pico_enable_stdio_uart(myapp 1)
pico_enable_stdio_usb(myapp 0)
pico_add_extra_outputs(myapp)
```

Call `usb_device_task()` on every main-loop pass. SD access goes through SdFat:
`SdFs sd; sd.begin(SD_CONFIG);` with `#include "SdFat.h"` and
`#include "sd_sdio_config.h"`.

Resources the HAL already claims: PIO0 SM0 (audio), PIO1 SM0-1 and all of
PIO1's instruction memory (SDIO), DMA channels 0, 4 and 5, DMA_IRQ_0 and
DMA_IRQ_1, UART0 and UART1, and SPI1.

## Changes from upstream

- Include paths changed to fit this layout. `sdcard.h` was renamed to
  `sd_sdio_config.h`, because on case-insensitive filesystems it shadows
  SdFat's `SdCard/SdCard.h`.
- `Trace::` logging is replaced by `hal/common/hal_trace.h`, which prints to
  stdio.
- `platform.cpp` no longer depends on the tracker framework (mutex, battery).
- The audio driver (`i2s_audio.c`) is a standalone rewrite built on upstream's
  PIO program, clock divider and level patching. It is not tied to the
  tracker's mixer or to core1.
- `midi_uart.c`, `usb_device.c` and `input.c` are small standalone versions of
  the upstream adapters.
- `chargfx_putc()` now advances the cursor (upstream left it in place, so
  `chargfx_print()` wrote a whole string into one cell). It also clips at the
  screen edge and only marks cells that actually changed. A new
  `chargfx_invalidate_all()` marks every cell for redraw.
- `glyphs.h` is upstream's `Foundation/Constants/SpecialCharacters.h`.

## Licences

The upstream code is BSD-3-Clause ([LICENSE.upstream](LICENSE.upstream)).
SdFat is MIT ([lib/SdFat/LICENSE.md](lib/SdFat/LICENSE.md)). The display font
is the Hourglass font by Damien Guard, embedded with permission, which
upstream says not to redistribute on its own
([hal/display/FONT-LICENSE.md](hal/display/FONT-LICENSE.md)).
