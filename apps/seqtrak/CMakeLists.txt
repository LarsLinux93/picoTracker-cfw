pt_add_app(seqtrak
  NAME "picoTracker-seqtrak"
  VERSION "0.4"
  SOURCES
    main.cpp
    monitor_page.cpp
    help_page.cpp
    midi_hub.cpp
    fx_page.cpp
)
# pt_midifx is GPL-3.0-or-later, so this firmware is too (see LICENSING.md)
target_link_libraries(seqtrak pt_seqtrak pt_midifx)
