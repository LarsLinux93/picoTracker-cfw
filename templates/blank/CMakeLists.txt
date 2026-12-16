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

include(pico_sdk_import.cmake)
include(pt_platform_import.cmake)

# Rename the project here. The firmware target below uses the same name, so
# the VS Code extension's Run / Debug buttons find it.
project(my-picotracker-app C CXX ASM)

pico_sdk_init()
pt_platform_init()

pt_add_app(${PROJECT_NAME}
  VERSION "0.1"
  SOURCES
    app/main.cpp
    app/hello_page.cpp
)
