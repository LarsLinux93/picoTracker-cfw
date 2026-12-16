# pt_sd: SD slot (detection, mount, card info) on top of SdFat + SDIO.
add_library(pt_sd INTERFACE)
target_sources(pt_sd INTERFACE ${CMAKE_CURRENT_LIST_DIR}/sd_slot.cpp)
target_include_directories(pt_sd INTERFACE ${CMAKE_CURRENT_LIST_DIR}/include)
target_link_libraries(pt_sd INTERFACE pt_hal)
