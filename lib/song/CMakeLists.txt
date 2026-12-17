# pt_song: song mode engine and song file format. GPL-3.0-or-later.
# Plain C++, no hardware dependencies; PC unit tests in test/.
add_library(pt_song INTERFACE)
target_sources(pt_song INTERFACE ${CMAKE_CURRENT_LIST_DIR}/song.cpp)
target_include_directories(pt_song INTERFACE ${CMAKE_CURRENT_LIST_DIR}/include)
target_link_libraries(pt_song INTERFACE pt_seqtrak pt_modgen pt_midifx)
