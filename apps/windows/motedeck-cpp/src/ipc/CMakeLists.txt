add_library(motedeck_ipc STATIC
    channel/channel_messages.cpp
    channel/channel_session.cpp
    channel/channel_session.h
    channel/channel_state.h
    channel/channel_worker.cpp
    channel/connection_ids.h
    channel/receiver_bindings.cpp
    channel/receiver_bindings.h
    channel/receiver_recovery_internal.h
    codec/codec.cpp
    codec/codec.h
    protocol/messages.cpp
    protocol/messages.h
    transport/local_transport.h
    ../platform/windows/ipc/windows_ipc.cpp
    ../platform/windows/ipc/windows_ipc.h
    ../platform/windows/ipc/windows_pipe_impl.h
    ../platform/windows/ipc/windows_pipe_policy.h
    protocol/channel.cpp
    protocol/channel.h
)
motedeck_configure_library(motedeck_ipc)
target_link_libraries(motedeck_ipc PUBLIC motedeck_core PRIVATE kernel32 advapi32 bcrypt)
