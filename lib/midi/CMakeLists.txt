# pt_midi: MIDI parser, message decoding, note names. No hardware deps.
add_library(pt_midi INTERFACE)
target_sources(pt_midi INTERFACE ${CMAKE_CURRENT_LIST_DIR}/midi.cpp)
target_include_directories(pt_midi INTERFACE ${CMAKE_CURRENT_LIST_DIR}/include)
