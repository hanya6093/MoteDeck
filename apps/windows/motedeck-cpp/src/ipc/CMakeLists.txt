add_library(motedeck_ipc STATIC
    protocol/channel.cpp
    protocol/channel.h
)
motedeck_configure_library(motedeck_ipc)
target_link_libraries(motedeck_ipc PUBLIC motedeck_core)
