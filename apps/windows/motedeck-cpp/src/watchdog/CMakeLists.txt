motedeck_add_entry(watchdog main.cpp)
add_executable(MoteDeckWatchdog WIN32
    $<TARGET_OBJECTS:motedeck_entry_watchdog> ../app/process/entry_factory.cpp
)
motedeck_configure_program(MoteDeckWatchdog)
target_link_libraries(MoteDeckWatchdog PRIVATE
    motedeck_core motedeck_windows motedeck_ipc Qt5::Core motedeck_process motedeck_common
)
