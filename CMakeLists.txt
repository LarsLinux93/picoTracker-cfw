# picoTracker platform: hardware layer + app libraries for custom firmware.
#
# Two ways this file is used:
#  - added by an app project (via pt_platform_import.cmake): defines the
#    libraries pt_hal, pt_ui, pt_midi, pt_sd and the pt_add_app() function;
#  - opened/built on its own (platform development): also sets up the Pico
#    SDK and builds the examples.
cmake_minimum_required(VERSION 3.13)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  set(PT_PLATFORM_STANDALONE ON)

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
  project(picotracker-platform C CXX ASM)
  pico_sdk_init()
endif()

include(${CMAKE_CURRENT_LIST_DIR}/cmake/pt_platform.cmake)

add_subdirectory(hal)
add_subdirectory(lib/ui)
add_subdirectory(lib/midi)
add_subdirectory(lib/sd)
add_subdirectory(lib/seqtrak)
add_subdirectory(lib/modgen)
add_subdirectory(lib/midifx)
add_subdirectory(lib/song)

if(PT_PLATFORM_STANDALONE)
  add_subdirectory(examples/hwtest)
  add_subdirectory(apps/seqtrak)
endif()
