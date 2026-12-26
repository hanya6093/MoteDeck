add_library(motedeck_buttons STATIC
    ordinary_buttons.cpp
    ordinary_buttons.h
)
motedeck_configure_library(motedeck_buttons)
target_link_libraries(motedeck_buttons PRIVATE motedeck_core)
