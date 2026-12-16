# pt_ui: app shell (init/run loop), pages, menu, keys, text UI helpers.
# INTERFACE library: compiled into each app, like pico-sdk libraries.
add_library(pt_ui INTERFACE)
target_sources(pt_ui INTERFACE
  ${CMAKE_CURRENT_LIST_DIR}/app.cpp
  ${CMAKE_CURRENT_LIST_DIR}/keys.cpp
  ${CMAKE_CURRENT_LIST_DIR}/ui.cpp
  ${CMAKE_CURRENT_LIST_DIR}/menu.cpp
  ${CMAKE_CURRENT_LIST_DIR}/update_page.cpp
)
target_include_directories(pt_ui INTERFACE ${CMAKE_CURRENT_LIST_DIR}/include)
target_link_libraries(pt_ui INTERFACE pt_hal)
