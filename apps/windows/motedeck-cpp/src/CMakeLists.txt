add_library(motedeck_core STATIC
    core/input_snapshot.h
    core/input_time.cpp
    core/input_time.h
    core/process_role.cpp
    core/process_role.h
    core/remote_profile.h
)
motedeck_configure_library(motedeck_core)

add_library(motedeck_common STATIC
    common/diagnostics/admission_gate.h
    common/diagnostics/event.h
    common/diagnostics/event_codec.cpp
    common/diagnostics/event_codec.h
    common/diagnostics/event_sink.h
    common/diagnostics/fault_book.cpp
    common/diagnostics/fault_book.h
    common/diagnostics/flush_coordinator.h
    common/diagnostics/log_export.h
    common/diagnostics/local_destination.cpp
    common/diagnostics/local_destination.h
    common/diagnostics/log_platform.h
    common/diagnostics/log_snapshot.cpp
    common/diagnostics/log_snapshot.h
    common/diagnostics/log_writer.cpp
    common/diagnostics/log_writer.h
    common/diagnostics/process_log.cpp
    common/diagnostics/process_log.h
    common/diagnostics/qt_log_bridge.cpp
    common/diagnostics/qt_log_bridge.h
    common/diagnostics/request_correlation.cpp
    common/diagnostics/snapshot_data.cpp
    common/diagnostics/snapshot_data.h
    common/diagnostics/snapshot_probe.cpp
    common/diagnostics/zip_store.cpp
)
motedeck_configure_library(motedeck_common)
target_link_libraries(motedeck_common PUBLIC motedeck_core PRIVATE Qt5::Core)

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

add_library(motedeck_device_discovery STATIC
    device/discovery/catalog.cpp
    device/discovery/catalog.h
    device/discovery/failure.h
    device/discovery/identity.cpp
    device/discovery/identity.h
    device/discovery/paired.cpp
    device/discovery/paired.h
    device/discovery/query_control.cpp
    device/discovery/query_control.h
    device/discovery/query_slot.h
    device/discovery/selected_match_p.h
    device/discovery/worker.cpp
    device/discovery/worker.h
)
motedeck_configure_library(motedeck_device_discovery)
target_link_libraries(motedeck_device_discovery PUBLIC motedeck_config PRIVATE motedeck_core)

add_library(motedeck_windows_paired STATIC
    platform/windows/device/paired/ble_api.h
    platform/windows/device/paired/paired_work_p.h
    platform/windows/device/paired/paired_source.cpp
    platform/windows/device/paired/property_names.cpp
    platform/windows/device/paired/property_names.h
    platform/windows/device/paired/selected_query.cpp
    platform/windows/device/paired/selected_query.h
    platform/windows/device/paired/windows_paired.cpp
    platform/windows/device/paired/windows_paired.h
)
motedeck_configure_library(motedeck_windows_paired)
target_link_libraries(motedeck_windows_paired PUBLIC motedeck_device_discovery PRIVATE windowsapp)

add_library(motedeck_windows_hid_inventory STATIC
    platform/windows/device/hid/association_p.h
    platform/windows/device/hid/device_info_set.cpp
    platform/windows/device/hid/device_info_set.h
    platform/windows/device/hid/hardware_ids.cpp
    platform/windows/device/hid/hardware_ids.h
    platform/windows/device/hid/hid_api.h
    platform/windows/device/hid/selected_interfaces.cpp
    platform/windows/device/hid/selected_interfaces.h
    platform/windows/device/hid/windows_hid.cpp
)
motedeck_configure_library(motedeck_windows_hid_inventory)
target_link_libraries(motedeck_windows_hid_inventory
    PUBLIC motedeck_device_discovery
    PRIVATE motedeck_windows_paired setupapi cfgmgr32 hid
)

add_library(motedeck_services STATIC
    services/profile_support.cpp
    services/profile_support.h
)
motedeck_configure_library(motedeck_services)
target_link_libraries(motedeck_services PRIVATE motedeck_core)

add_library(motedeck_windows STATIC
    platform/windows/diagnostics/log_platform.h
    platform/windows/diagnostics/windows_archive.cpp
    platform/windows/diagnostics/windows_archive.h
    platform/windows/diagnostics/windows_files.cpp
    platform/windows/diagnostics/windows_files.h
    platform/windows/diagnostics/windows_log_platform.cpp
    platform/windows/diagnostics/windows_log_platform.h
    platform/windows/diagnostics/windows_maintenance.cpp
    platform/windows/diagnostics/windows_queue.cpp
    platform/windows/diagnostics/windows_queue.h
    platform/windows/diagnostics/windows_session.cpp
    platform/windows/diagnostics/windows_session.h
    platform/windows/process/entry_signal.cpp
    platform/windows/process/entry_signal.h
    platform/windows/process_identity.cpp
    platform/windows/process_identity.h
)
motedeck_configure_library(motedeck_windows)
target_link_libraries(motedeck_windows PRIVATE motedeck_common kernel32 shell32 ole32 wtsapi32 advapi32)

add_library(motedeck_ui STATIC
    ui/main_window.cpp
    ui/main_window.h
)
motedeck_configure_library(motedeck_ui)
set_target_properties(motedeck_ui PROPERTIES AUTOMOC ON)
target_link_libraries(motedeck_ui PUBLIC Qt5::Widgets)

add_library(motedeck_process STATIC
    app/process/bridge_confirmation.h
    app/process/entry.cpp
    app/process/entry.h
    app/process/entry_diagnostics.cpp
    app/process/entry_diagnostics.h
    app/process/entry_host.cpp
    app/process/entry_host.h
)
motedeck_configure_library(motedeck_process)
target_link_libraries(motedeck_process PUBLIC motedeck_common PRIVATE motedeck_windows Qt5::Core)

function(motedeck_add_entry role source)
    set(target motedeck_entry_${role})
    add_library(${target} OBJECT "${source}")
    motedeck_configure_target(${target})
    target_link_libraries(${target} PRIVATE motedeck_process Qt5::Core ${ARGN})
endfunction()

motedeck_add_entry(widget app/widget_main.cpp motedeck_ui)
motedeck_add_entry(service app/service_main.cpp motedeck_services motedeck_buttons)
motedeck_add_entry(receiver receiver/main.cpp)

add_executable(MoteDeckWidget WIN32 $<TARGET_OBJECTS:motedeck_entry_widget> app/process/entry_factory.cpp)
motedeck_configure_program(MoteDeckWidget)
target_link_libraries(MoteDeckWidget PRIVATE
    motedeck_core motedeck_windows motedeck_ipc Qt5::Core motedeck_ui motedeck_process motedeck_common
)

add_executable(MoteDeckService WIN32 $<TARGET_OBJECTS:motedeck_entry_service> app/process/entry_factory.cpp)
motedeck_configure_program(MoteDeckService)
target_link_libraries(MoteDeckService PRIVATE
    motedeck_core motedeck_windows motedeck_ipc Qt5::Core motedeck_services motedeck_buttons
    motedeck_process motedeck_common
)

add_executable(MoteDeckReceiver WIN32 $<TARGET_OBJECTS:motedeck_entry_receiver> app/process/entry_factory.cpp)
motedeck_configure_program(MoteDeckReceiver)
target_link_libraries(MoteDeckReceiver PRIVATE
    motedeck_core motedeck_windows motedeck_ipc Qt5::Core motedeck_process motedeck_common
)

add_subdirectory(watchdog)
