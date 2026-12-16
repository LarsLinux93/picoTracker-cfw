# Helpers for apps built on the picoTracker platform. Included by the
# platform's CMakeLists.txt, so they are available once the platform has been
# added (see pt_platform_import.cmake).

# pt_add_app(<target> SOURCES <files...> [NAME <program name>] [VERSION <v>])
#
# Creates a firmware executable linked against every platform library
# (pt_hal, pt_ui, pt_midi, pt_sd) with the platform's conventions:
#  - printf/stdio on the debug UART (UART1, GP24 TX / GP25 RX, 115200 baud);
#    USB is owned by pt_hal (CDC serial + USB-MIDI), so pico_stdio_usb is off
#  - -Wall -Wextra for the app's own C++ code
#  - .uf2/.hex/.bin/.map outputs
function(pt_add_app target)
  cmake_parse_arguments(ARG "" "NAME;VERSION" "SOURCES" ${ARGN})
  if(NOT ARG_SOURCES)
    message(FATAL_ERROR "pt_add_app(${target}): SOURCES is required")
  endif()
  if(NOT ARG_NAME)
    set(ARG_NAME ${target})
  endif()
  if(NOT ARG_VERSION)
    set(ARG_VERSION "0.1")
  endif()

  add_executable(${target} ${ARG_SOURCES})
  target_link_libraries(${target} pt_ui pt_midi pt_sd pt_hal)
  target_compile_options(${target} PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra>)

  pico_set_program_name(${target} "${ARG_NAME}")
  pico_set_program_version(${target} "${ARG_VERSION}")
  pico_enable_stdio_uart(${target} 1)
  pico_enable_stdio_usb(${target} 0)
  pico_add_extra_outputs(${target})
endfunction()
