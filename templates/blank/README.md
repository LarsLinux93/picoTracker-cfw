# my-picotracker-app

Custom picoTracker firmware built on the picoTracker platform.
(Add a link to your platform repo here.)

## Setup

The build needs the platform. Use one of:

- a submodule: `git submodule add <platform-url> external/picotracker-platform`
- a local checkout: set `PT_PLATFORM_PATH=/path/to/picotracker-platform` in
  your environment, or pass `-DPT_PLATFORM_PATH=...` to CMake
- a clone at configure time: `-DPT_PLATFORM_FETCH_FROM_GIT=ON
  -DPT_PLATFORM_GIT_URL=<url>`

Then open the folder in VS Code with the Raspberry Pi Pico extension and use
**Compile Project**, or from a terminal:

```sh
cmake -S . -B build -G Ninja
ninja -C build
```

## Flashing

On the device, choose **Firmware update** in the menu (or type `b` on the USB
serial port). Then copy `build/<project>.uf2` to the `RPI-RP2` drive, or run
`picotool load -x build/<project>.uf2`.

## Code

- `app/main.cpp`: board setup and the main menu
- `app/*_page.cpp`: one page per screen (see `pt/page.h` in the platform)
