add_library(motedeck_core STATIC
    core/process_role.cpp
    core/process_role.h
    core/remote_profile.h
)
motedeck_configure_library(motedeck_core)

add_subdirectory(ipc)
add_subdirectory(buttons)

add_library(motedeck_config STATIC
    config/actions.cpp
    config/candidate_verification.cpp
    config/candidate_verification.h
    config/changes.cpp
    config/changes.h
    config/document_codec.cpp
    config/document_codec.h
    config/documents.h
    config/entity_key.cpp
    config/entity_key.h
    config/mapping_internal.h
    config/mapping_view.cpp
    config/mapping_view.h
    config/profile_library.cpp
    config/remote_records.cpp
    config/shortcuts.cpp
    config/snapshot.cpp
    config/snapshot.h
    config/snapshot_internal.h
    config/unicode_data.h
)
motedeck_configure_library(motedeck_config)
target_link_libraries(motedeck_config PRIVATE motedeck_core motedeck_buttons Qt5::Core)

add_library(motedeck_services STATIC
    services/profile_support.cpp
    services/profile_support.h
)
motedeck_configure_library(motedeck_services)
target_link_libraries(motedeck_services PRIVATE motedeck_core)

add_library(motedeck_windows STATIC
    platform/windows/process_identity.cpp
    platform/windows/process_identity.h
)
motedeck_configure_library(motedeck_windows)
target_link_libraries(motedeck_windows PRIVATE kernel32)

add_library(motedeck_ui STATIC
    ui/main_window.cpp
    ui/main_window.h
)
motedeck_configure_library(motedeck_ui)
set_target_properties(motedeck_ui PROPERTIES AUTOMOC ON)
target_link_libraries(motedeck_ui PUBLIC Qt5::Widgets)

add_executable(MoteDeckWidget WIN32 app/widget_main.cpp)
motedeck_configure_program(MoteDeckWidget)
target_link_libraries(MoteDeckWidget PRIVATE
    motedeck_core motedeck_windows motedeck_ipc Qt5::Core motedeck_ui
)

add_executable(MoteDeckService WIN32 app/service_main.cpp)
motedeck_configure_program(MoteDeckService)
target_link_libraries(MoteDeckService PRIVATE
    motedeck_core motedeck_windows motedeck_ipc Qt5::Core motedeck_services motedeck_buttons
)

add_executable(MoteDeckReceiver WIN32 receiver/main.cpp)
motedeck_configure_program(MoteDeckReceiver)
target_link_libraries(MoteDeckReceiver PRIVATE
    motedeck_core motedeck_windows motedeck_ipc Qt5::Core
)

add_subdirectory(watchdog)
