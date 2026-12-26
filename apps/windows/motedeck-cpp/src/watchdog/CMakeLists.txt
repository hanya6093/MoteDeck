add_executable(MoteDeckWatchdog WIN32 main.cpp)
motedeck_configure_program(MoteDeckWatchdog)
target_link_libraries(MoteDeckWatchdog PRIVATE
    motedeck_core motedeck_windows motedeck_ipc Qt5::Core
)
