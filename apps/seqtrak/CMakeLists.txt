pt_add_app(seqtrak
  NAME "picoTracker-seqtrak"
  VERSION "0.1"
  SOURCES
    main.cpp
    monitor_page.cpp
    help_page.cpp
)
target_link_libraries(seqtrak pt_seqtrak)
