cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.3.1)
set(toolchainVersion 13_2_Rel1)
set(picotoolVersion 2.3.1)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
# picoTracker "pico" edition: RP2040 on a Pico-compatible layout.
set(PICO_BOARD pico CACHE STRING "Board type")

include(pico_sdk_import.cmake)

project(picoTracker-cfw C CXX ASM)

pico_sdk_init()

# Hardware layer (pins, drivers) and vendored SdFat
add_subdirectory(hal)

# ---------------------------------------------------------------------------
# Main firmware: hardware test menu (app/). Named after the project so the
# VS Code extension's Run / Debug / Flash buttons pick it up.
add_executable(picoTracker-cfw
    app/main.cpp
    app/keys.cpp
    app/ui.cpp
    app/audio_engine.cpp
    app/page_menu.cpp
    app/page_screen.cpp
    app/page_buttons.cpp
    app/page_audio.cpp
    app/page_midi.cpp
    app/page_sd.cpp
    app/page_update.cpp
)
target_compile_options(picoTracker-cfw PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra>)
pico_set_program_name(picoTracker-cfw "picoTracker-cfw")
pico_set_program_version(picoTracker-cfw "0.1")
# stdio goes to the debug UART (UART1, GP24/25); USB is used by pt_hal for
# CDC + MIDI, so pico_stdio_usb must stay off.
pico_enable_stdio_uart(picoTracker-cfw 1)
pico_enable_stdio_usb(picoTracker-cfw 0)
target_link_libraries(picoTracker-cfw pt_hal)
pico_add_extra_outputs(picoTracker-cfw)
