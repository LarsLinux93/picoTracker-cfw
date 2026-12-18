# picoTracker platform

Libraries for writing custom firmware for the **picoTracker** ("pico"
edition, RP2040): a hardware layer, a small page-based UI framework, MIDI and
SD card helpers. The hardware layer is taken from the official firmware,
[xiphonics/picoTracker](https://github.com/xiphonics/picoTracker), at the
commit in [hal/UPSTREAM_COMMIT](hal/UPSTREAM_COMMIT).

Each app is its own project that uses this repo the way projects use the
pico-sdk. Start from [templates/blank](templates/blank).

## Layout

```
CMakeLists.txt          library targets; standalone it also builds the examples
cmake/
  pt_platform.cmake       pt_add_app()
  pt_platform_import.cmake  copy into app projects (template has it)
hal/          pt_hal    drivers: board/clocks, LCD, keys, I2S audio, TRS MIDI,
                        USB (CDC + MIDI), SDIO
lib/ui/       pt_ui     app shell (pt::init/run), Page, MenuPage, keys,
                        text UI helpers, firmware update page
lib/midi/     pt_midi   MIDI parser, message decoding, note names
lib/sd/       pt_sd     SD slot: detection, mounting, card info
lib/SdFat/              SdFat 2.3.1 as vendored by upstream (FAT + exFAT)
lib/seqtrak/  pt_seqtrak  Yamaha SEQTRAK SysEx: build, parse, checksum, names,
                        sound parameter tables (generated), SoundImage
                        (portable C++, GPL-3; unit tests in lib/seqtrak/test)
lib/modgen/   pt_modgen   LFO, envelope, chaos, balls, fade, note generators,
                        from Ornament & Crime (unit tests in lib/modgen/test)
lib/midifx/   pt_midifx   MIDI effects ported from midipal, CC modulators,
                        router (GPL-3; unit tests in lib/midifx/test)
lib/song/     pt_song     song mode engine and song files (GPL-3; unit
                        tests in lib/song/test)
examples/hwtest/        hardware test app (menu of test pages)
apps/seqtrak/           SEQTRAK companion app (see its README)
templates/blank/        starting point for a new app project
```

## Starting a new app

1. Copy `templates/blank` to a new folder and `git init` it.
2. Make the platform available, one of:
   - **submodule** (recommended once this repo has a remote):
     `git submodule add <platform-url> external/picotracker-platform`
   - **local checkout**: set `PT_PLATFORM_PATH`, as an environment variable or
     with `-DPT_PLATFORM_PATH=/path/to/platform`
   - **clone at configure time**: `-DPT_PLATFORM_FETCH_FROM_GIT=ON
     -DPT_PLATFORM_GIT_URL=<url>` (optional `-DPT_PLATFORM_GIT_TAG=<tag>`)
3. Rename the project in `project(...)` in its `CMakeLists.txt`.
4. Open the folder in VS Code (Raspberry Pi Pico extension). Compile, Run and
   Debug work as usual.

An app's `main()`:

```cpp
#include "pt/app.h"
#include "pt/menu.h"

int main() {
  pt::init();                       // board, MIDI in, LCD, USB
  static const pt::MenuItem items[] = {
      {"Synth", "Play the synth", &synthPage},
      pt::MenuItem::separator(),
      {"Firmware update", "Reboot to USB bootloader", &pt::firmwareUpdatePage()},
  };
  static pt::MenuPage menu("My App", "MAIN MENU", items, 3);
  pt::run(menu);                    // never returns
}
```

and its `CMakeLists.txt` declares the firmware with
`pt_add_app(<name> SOURCES ...)`. That links every platform library, sends
`printf` to the debug UART and creates the `.uf2`.

## Libraries

### pt_ui: pages and the app loop

- `pt::Page`: override `title()`, `draw()` and optionally `enter()`,
  `exit()`, `update(keys)`.
  - `draw()` runs at about 30 Hz and redraws the whole page. Only characters
    that changed are sent to the LCD.
  - `update()` runs on every loop pass, for input and I/O.
- `pt::run(home)` runs the loop:
  - NAV+LEFT returns to the home page. Pages where `longBack()` is true need
    it held for 1 s.
  - The title bar shows `USB` while a computer has the device mounted.
  - Incoming MIDI is discarded unless the current page sets `usesMidi()`,
    or the app sets `AppConfig::discardUnusedMidi = false` because a
    background task reads MIDI itself.
  - `ownsDisplay()` pages draw on the LCD directly, with no title bar or
    automatic text refresh.
- `pt::open(page)` / `pt::back()` switch pages. `pt::setBackgroundTask(fn)`
  runs work on every pass, whichever page is open.
- `pt::Keys` (passed to `update()`): `held`, `pressed`, `released`, and
  `repeat` (auto-repeat for the arrow keys). Debounced.
- `pt::ui` draws on a 32x24 character grid:
  - `row`, `text`, `textf`, `box`, `bar`, `hline`, `fill`, `header`, `footer`
  - colour roles: `TEXT`, `DIM`, `ACCENT`, `OK`, `WARN`, ...
  - layout rows: `ROW_FIRST` .. `ROW_LAST` hold the page content
  - `glyphs.h` has codes for the font's special characters (key icons, box
    lines, blocks).
- `pt::firmwareUpdatePage()` confirms with ENTER, then reboots into the USB
  bootloader. Keep it in every app's menu. In every app, typing `b` on the
  USB serial port does the same.

### pt_midi

`pt::midi::Parser` turns a raw byte stream into `Event`s. It handles running
status, realtime bytes inside other messages, and SysEx length. Also:
- `usbPacketLength()`, to feed USB-MIDI packets to the parser
- `describe()` and `formatHex()`, for display
- `noteName()` and `noteHz()`
- `noteOn()` and `noteOff()` message builders

### pt_sd

`pt::sdSlot()` is the card slot:
- `probe()` initialises the card and mounts it.
- `poll()` detects insertion and removal. The board has no card-detect
  switch, so it retries about once a second.
- `info()` gives type, capacity, CID (maker, serial number, date), filesystem
  type and cluster size.
- `freeBytes()` counts free space.
- `fs()` returns the SdFat `SdFs`, for files and directories.

`pt::formatSize()` prints sizes like `1.2 GB`.

### pt_hal: hardware

| Block | Peripheral | Pins |
|---|---|---|
| LCD 320x240 (ST7789 or ILI9341) | SPI1 @ 48 MHz | CS 20, DC 21, RST 22, SCK 26, MOSI 27, backlight PWM 23 |
| Buttons (active low) | GPIO + pull-ups | LEFT 8, DOWN 9, RIGHT 10, UP 11, ALT 12, EDIT 13, ENTER 14, NAV 15, PLAY 16 |
| Audio DAC (I2S, no control bus) | PIO0 SM0, DMA ch0, DMA_IRQ_0 | DATA 17, BCLK 18, LRCLK 19 |
| microSD (4-bit SDIO) | PIO1 SM0/1, DMA ch4/5, DMA_IRQ_1 | CLK 2, CMD 3, D0-D3 4-7 |
| TRS MIDI | UART0 @ 31250 | OUT 0, IN 1 |
| Debug serial (stdio) | UART1 @ 115200 | TX 24, RX 25 |
| USB | CDC serial + MIDI | - |

The C APIs:
- `board/platform.h`: init, backlight, reboot, bootloader, `millis()`
- `chargfx.h`: character display
- `input.h`: `scanKeys()`
- `i2s_audio.h`: 44.1 kHz stereo output through a fill callback that runs in
  the DMA interrupt
- `midi_uart.h`: TRS MIDI
- `usb_device.h`: USB MIDI and the USB serial port

`pt::init()` calls the required init functions for you.

Notes:
- **Clock:** `clk_sys` runs at 220.5 MHz (exactly 5000 x 44.1 kHz), and the
  audio clock divider depends on it.
- **LCD type:** current boards use ST7789, the default. For older ILI9341
  boards, configure with `-DPT_LCD=LCD_ILI9341`.
- **Resources already in use:**
  - PIO0 SM0 (audio)
  - PIO1 SM0-1 and all of PIO1's instruction memory (SDIO)
  - DMA channels 0, 4 and 5, DMA_IRQ_0 and DMA_IRQ_1
  - UART0, UART1 and SPI1

## Building this repo (platform development)

Building the repo on its own builds the examples:

```sh
export PICO_SDK_PATH=~/.pico-sdk/sdk/2.3.1
export PATH=~/.pico-sdk/toolchain/13_2_Rel1/bin:~/.pico-sdk/cmake/v4.3.4/bin:~/.pico-sdk/ninja/v1.13.2:$PATH
cmake -S . -B build -G Ninja
ninja -C build
```

This produces `build/examples/hwtest/hwtest.uf2` and
`build/apps/seqtrak/seqtrak.uf2`. Run the unit tests on a PC with
`lib/seqtrak/test/run.sh`, `lib/modgen/test/run.sh`,
`lib/midifx/test/run.sh` and `lib/song/test/run.sh`.

Licences differ by folder: see [LICENSING.md](LICENSING.md). The SEQTRAK
firmware is GPL-3.0-or-later because it uses the midipal effects. In VS Code, Compile Project
works here too. The Run and Debug buttons are meant for app projects (they
look for an executable named after the project).

To flash, choose **Firmware update** on the device, or type `b` on the USB
serial port. Then copy the `.uf2` to the `RPI-RP2` drive, or run
`picotool load -x <file>.uf2`. On a device without this firmware yet, hold
BOOTSEL while plugging in USB.

## Hardware test example (`examples/hwtest`)

| Page | What it does | Keys |
|---|---|---|
| Screen | Full-screen red, green, blue, white, black, grey, cyan, magenta, yellow, then RGB/grey gradients, a grid with edge and corner markers, a checkerboard, and the 16 UI palette colours | LEFT/RIGHT (or UP/DOWN) previous/next, PLAY auto-cycle (1.5 s each) |
| Buttons | Keys drawn in their physical layout. Held keys light up and tested keys turn green, with a count of keys tested so far | hold NAV+LEFT to leave |
| Audio | Test tone with note name, frequency and a volume bar | LEFT/RIGHT pitch +/-1 semitone, UP/DOWN volume +/-2 dB (-60..0 dBFS), PLAY on/off, ENTER waveform, EDIT L+R / L / R, ALT DAC level |
| MIDI USB / MIDI Serial | Decoded log, in/out counts, clock BPM | PLAY thru on/off (echoes the port's input back out of the same port), ENTER test note C-4, EDIT clear log |
| SD Card | Polls for a card every second. Shows type, capacity, maker, serial number, format and the first root entries | ENTER count free space, EDIT reload |
| Firmware update | Reboots into the USB bootloader | ENTER confirm |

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
