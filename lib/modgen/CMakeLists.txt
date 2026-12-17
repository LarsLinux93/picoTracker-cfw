# pt_modgen: modulation sources (LFO, envelope, chaos, bouncing ball, fade).
# GPL-3.0-or-later; files ported from Ornament & Crime keep their MIT notice.
# Plain C++, no hardware dependencies; PC unit tests in test/.
add_library(pt_modgen INTERFACE)
target_sources(pt_modgen INTERFACE
  ${CMAKE_CURRENT_LIST_DIR}/resources.cpp
  ${CMAKE_CURRENT_LIST_DIR}/poly_lfo.cpp
  ${CMAKE_CURRENT_LIST_DIR}/envelope.cpp
  ${CMAKE_CURRENT_LIST_DIR}/lorenz.cpp
  ${CMAKE_CURRENT_LIST_DIR}/bytebeat.cpp
)
target_include_directories(pt_modgen INTERFACE ${CMAKE_CURRENT_LIST_DIR}/include)
