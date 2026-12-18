pt_add_app(seqtrak
  NAME "picoTracker-seqtrak"
  VERSION "0.8"
  SOURCES
    main.cpp
    monitor_page.cpp
    help_page.cpp
    midi_hub.cpp
    fx_page.cpp
    song_page.cpp
    song_state.cpp
    sound_page.cpp
)
# Our libraries are GPL-3.0-or-later, so this firmware is too (LICENSING.md)
target_link_libraries(seqtrak pt_seqtrak pt_midifx pt_song pt_sd)
