# picoTracker hardware layer.
#
#   pt_hal     - board init, display, buttons, I2S audio, TRS MIDI, USB.
#                INTERFACE library: sources compile into each app, the way
#                pico-sdk libraries do.
#   pt_sdcard  - SDIO driver + SdFat (FAT16/32 + exFAT). Static library so
#                SdFat's config and warning flags stay contained.

set(PT_LCD LCD_ST7789 CACHE STRING
    "LCD controller: LCD_ST7789 (current picoTracker boards) or LCD_ILI9341")
set_property(CACHE PT_LCD PROPERTY STRINGS LCD_ST7789 LCD_ILI9341)

# ---------------------------------------------------------------------------
add_library(pt_hal INTERFACE)

target_sources(pt_hal INTERFACE
  ${CMAKE_CURRENT_LIST_DIR}/board/platform.cpp
  ${CMAKE_CURRENT_LIST_DIR}/display/ili9341.c
  ${CMAKE_CURRENT_LIST_DIR}/display/chargfx.c
  ${CMAKE_CURRENT_LIST_DIR}/input/input.c
  ${CMAKE_CURRENT_LIST_DIR}/audio/i2s_audio.c
  ${CMAKE_CURRENT_LIST_DIR}/midi/midi_uart.c
  ${CMAKE_CURRENT_LIST_DIR}/usb/usb_device.c
  ${CMAKE_CURRENT_LIST_DIR}/usb/usb_descriptors.c
)

target_include_directories(pt_hal INTERFACE
  ${CMAKE_CURRENT_LIST_DIR}
  ${CMAKE_CURRENT_LIST_DIR}/display
  ${CMAKE_CURRENT_LIST_DIR}/input
  ${CMAKE_CURRENT_LIST_DIR}/audio
  ${CMAKE_CURRENT_LIST_DIR}/midi
  ${CMAKE_CURRENT_LIST_DIR}/usb   # also provides tusb_config.h to TinyUSB
)

target_compile_definitions(pt_hal INTERFACE
  ${PT_LCD}
  # picoTracker hardware: 16MB flash, slow-starting crystal on some boards
  # (https://github.com/raspberrypi/pico-sdk/pull/457)
  PICO_FLASH_SIZE_BYTES=16*1024*1024
  PICO_XOSC_STARTUP_DELAY_MULTIPLIER=64
  # stdio/debug UART is UART1 on the board's debug header (GP24 TX, GP25 RX)
  PICO_DEFAULT_UART=1
  PICO_DEFAULT_UART_TX_PIN=24
  PICO_DEFAULT_UART_RX_PIN=25
)

target_link_libraries(pt_hal INTERFACE
  pt_sdcard
  pico_stdlib
  pico_unique_id
  hardware_spi
  hardware_pio
  hardware_dma
  hardware_pwm
  hardware_uart
  hardware_pll
  hardware_clocks
  tinyusb_device
)

pico_generate_pio_header(pt_hal ${CMAKE_CURRENT_LIST_DIR}/audio/audio_i2s.pio)

# ---------------------------------------------------------------------------
set(SDFAT_SRC ${CMAKE_CURRENT_LIST_DIR}/../lib/SdFat/src)

# Same SdFat translation units upstream picoTracker builds.
add_library(pt_sdcard STATIC
  ${CMAKE_CURRENT_LIST_DIR}/sdcard/sdio.cpp
  ${CMAKE_CURRENT_LIST_DIR}/sdcard/sd_card_sdio.cpp

  ${SDFAT_SRC}/FreeStack.cpp
  ${SDFAT_SRC}/MinimumSerial.cpp
  ${SDFAT_SRC}/SdCard/SdCardInfo.cpp
  ${SDFAT_SRC}/SdCard/SdSpiCard/SdSpiCard.cpp
  ${SDFAT_SRC}/common/FmtNumber.cpp
  ${SDFAT_SRC}/common/FsCache.cpp
  ${SDFAT_SRC}/common/FsDateTime.cpp
  ${SDFAT_SRC}/common/FsName.cpp
  ${SDFAT_SRC}/common/FsStructs.cpp
  ${SDFAT_SRC}/common/FsUtf.cpp
  ${SDFAT_SRC}/common/PrintBasic.cpp
  ${SDFAT_SRC}/common/upcase.cpp
  ${SDFAT_SRC}/FsLib/FsFile.cpp
  ${SDFAT_SRC}/FsLib/FsNew.cpp
  ${SDFAT_SRC}/FsLib/FsVolume.cpp
  ${SDFAT_SRC}/FatLib/FatFile.cpp
  ${SDFAT_SRC}/FatLib/FatFileLFN.cpp
  ${SDFAT_SRC}/FatLib/FatFilePrint.cpp
  ${SDFAT_SRC}/FatLib/FatFileSFN.cpp
  ${SDFAT_SRC}/FatLib/FatName.cpp
  ${SDFAT_SRC}/FatLib/FatPartition.cpp
  ${SDFAT_SRC}/FatLib/FatVolume.cpp
  ${SDFAT_SRC}/ExFatLib/ExFatFile.cpp
  ${SDFAT_SRC}/ExFatLib/ExFatFilePrint.cpp
  ${SDFAT_SRC}/ExFatLib/ExFatFileWrite.cpp
  ${SDFAT_SRC}/ExFatLib/ExFatName.cpp
  ${SDFAT_SRC}/ExFatLib/ExFatPartition.cpp
  ${SDFAT_SRC}/ExFatLib/ExFatVolume.cpp
)

pico_generate_pio_header(pt_sdcard ${CMAKE_CURRENT_LIST_DIR}/sdcard/sdio.pio)

target_include_directories(pt_sdcard PUBLIC
  ${CMAKE_CURRENT_LIST_DIR}
  ${CMAKE_CURRENT_LIST_DIR}/sdcard
  ${SDFAT_SRC}
)

# SdFat's build-time configuration must be identical for the library and for
# every file that includes SdFat.h, so it is force-included for both.
target_compile_options(pt_sdcard
  PUBLIC "$<$<COMPILE_LANGUAGE:CXX>:SHELL:-include ${CMAKE_CURRENT_LIST_DIR}/sdcard/sdfatConfig.h>"
  PRIVATE -Wno-unused-parameter -Wno-missing-field-initializers
)

# Headers only: the implementations are compiled into the app via pt_hal.
target_link_libraries(pt_sdcard PRIVATE
  pico_stdlib_headers
  hardware_pio_headers
  hardware_dma_headers
  hardware_gpio_headers
)
