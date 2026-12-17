# pt_seqtrak: Yamaha SEQTRAK SysEx framing (Data List p.111-116 and the
# seqtrak-editor spec). Plain C++, no hardware dependencies, so it also builds
# on a PC for the unit tests in test/. GPL-3.0-or-later (see LICENSING.md).
add_library(pt_seqtrak INTERFACE)
target_sources(pt_seqtrak INTERFACE
  ${CMAKE_CURRENT_LIST_DIR}/sysex.cpp
  ${CMAKE_CURRENT_LIST_DIR}/params.cpp
  ${CMAKE_CURRENT_LIST_DIR}/params_gen.cpp
  ${CMAKE_CURRENT_LIST_DIR}/tables_gen.cpp
  ${CMAKE_CURRENT_LIST_DIR}/sound_image.cpp)
target_include_directories(pt_seqtrak INTERFACE ${CMAKE_CURRENT_LIST_DIR}/include)
