# Locates the picoTracker platform for an app project. Copy this file into
# your project (the blank template already has it), then:
#
#   include(pico_sdk_import.cmake)
#   include(pt_platform_import.cmake)   # before project()
#   project(myapp C CXX ASM)
#   pico_sdk_init()
#   pt_platform_init()                  # after pico_sdk_init()
#   pt_add_app(myapp SOURCES ...)
#
# The platform is looked for, in order:
#   1. PT_PLATFORM_PATH, as a CMake variable (-DPT_PLATFORM_PATH=...) or an
#      environment variable
#   2. external/picotracker-platform inside the project (git submodule)
#   3. a fresh clone, if PT_PLATFORM_FETCH_FROM_GIT is ON: from
#      PT_PLATFORM_GIT_URL at PT_PLATFORM_GIT_TAG (default: main)

foreach(var PT_PLATFORM_PATH PT_PLATFORM_FETCH_FROM_GIT PT_PLATFORM_GIT_URL
            PT_PLATFORM_GIT_TAG)
  if(DEFINED ENV{${var}} AND (NOT ${var}))
    set(${var} $ENV{${var}})
    message("Using ${var} from environment ('${${var}}')")
  endif()
endforeach()

set(PT_PLATFORM_PATH "${PT_PLATFORM_PATH}" CACHE PATH
    "Path to the picoTracker platform")
set(PT_PLATFORM_FETCH_FROM_GIT "${PT_PLATFORM_FETCH_FROM_GIT}" CACHE BOOL
    "Clone the picoTracker platform from PT_PLATFORM_GIT_URL if not found")
set(PT_PLATFORM_GIT_URL "${PT_PLATFORM_GIT_URL}" CACHE STRING
    "Git URL of the picoTracker platform")
set(PT_PLATFORM_GIT_TAG "${PT_PLATFORM_GIT_TAG}" CACHE STRING
    "Branch, tag or commit of the picoTracker platform to clone")

if(NOT PT_PLATFORM_PATH)
  set(_pt_submodule "${CMAKE_CURRENT_LIST_DIR}/external/picotracker-platform")
  if(EXISTS "${_pt_submodule}/CMakeLists.txt")
    set(PT_PLATFORM_PATH "${_pt_submodule}")
  elseif(PT_PLATFORM_FETCH_FROM_GIT)
    if(NOT PT_PLATFORM_GIT_URL)
      message(FATAL_ERROR "PT_PLATFORM_FETCH_FROM_GIT is ON but PT_PLATFORM_GIT_URL is not set")
    endif()
    if(NOT PT_PLATFORM_GIT_TAG)
      set(PT_PLATFORM_GIT_TAG main)
    endif()
    include(FetchContent)
    message("Downloading picoTracker platform from ${PT_PLATFORM_GIT_URL}")
    FetchContent_Populate(
      picotracker_platform
      QUIET
      GIT_REPOSITORY ${PT_PLATFORM_GIT_URL}
      GIT_TAG ${PT_PLATFORM_GIT_TAG}
      SOURCE_DIR ${FETCHCONTENT_BASE_DIR}/picotracker_platform-src
      BINARY_DIR ${FETCHCONTENT_BASE_DIR}/picotracker_platform-build
      SUBBUILD_DIR ${FETCHCONTENT_BASE_DIR}/picotracker_platform-subbuild
    )
    set(PT_PLATFORM_PATH ${picotracker_platform_SOURCE_DIR})
  else()
    message(FATAL_ERROR
      "picoTracker platform not found. Either\n"
      "  - add it as a submodule: git submodule add <url> external/picotracker-platform\n"
      "  - or set PT_PLATFORM_PATH (CMake or environment) to a local checkout\n"
      "  - or set PT_PLATFORM_FETCH_FROM_GIT=ON and PT_PLATFORM_GIT_URL=<url>")
  endif()
endif()

get_filename_component(PT_PLATFORM_PATH "${PT_PLATFORM_PATH}" REALPATH
                       BASE_DIR "${CMAKE_CURRENT_LIST_DIR}")
if(NOT EXISTS "${PT_PLATFORM_PATH}/cmake/pt_platform.cmake")
  message(FATAL_ERROR
    "PT_PLATFORM_PATH ('${PT_PLATFORM_PATH}') is not a picoTracker platform checkout")
endif()
message("picoTracker platform: ${PT_PLATFORM_PATH}")

# picoTracker "pico" edition is an RP2040 on a Pico-compatible layout
set(PICO_BOARD pico CACHE STRING "Board type")

# Call after pico_sdk_init(): defines pt_hal, pt_ui, pt_midi, pt_sd and
# pt_add_app().
macro(pt_platform_init)
  add_subdirectory(${PT_PLATFORM_PATH} ${CMAKE_BINARY_DIR}/picotracker-platform)
endmacro()
