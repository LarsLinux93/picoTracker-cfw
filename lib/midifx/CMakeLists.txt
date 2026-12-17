# pt_midifx: MIDI effects ported from midipal, and a router. GPL-3.0-or-later
# (see COPYING): a firmware that links it must be shared under the GPL too.
# Plain C++, no hardware dependencies; PC unit tests in test/.
add_library(pt_midifx INTERFACE)
target_sources(pt_midifx INTERFACE
  ${CMAKE_CURRENT_LIST_DIR}/effect.cpp
  ${CMAKE_CURRENT_LIST_DIR}/note_stack.cpp
  ${CMAKE_CURRENT_LIST_DIR}/scheduler.cpp
  ${CMAKE_CURRENT_LIST_DIR}/notes.cpp
  ${CMAKE_CURRENT_LIST_DIR}/arpeggiator.cpp
  ${CMAKE_CURRENT_LIST_DIR}/delay.cpp
  ${CMAKE_CURRENT_LIST_DIR}/scale_processor.cpp
  ${CMAKE_CURRENT_LIST_DIR}/chord_memory.cpp
  ${CMAKE_CURRENT_LIST_DIR}/router.cpp
  ${CMAKE_CURRENT_LIST_DIR}/modulators.cpp
  ${CMAKE_CURRENT_LIST_DIR}/generators.cpp
)
target_include_directories(pt_midifx INTERFACE ${CMAKE_CURRENT_LIST_DIR}/include)
target_link_libraries(pt_midifx INTERFACE pt_modgen)
