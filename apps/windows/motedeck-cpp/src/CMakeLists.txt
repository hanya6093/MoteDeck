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
    device/discovery/worker.cpp
    device/discovery/worker.h
)
motedeck_configure_library(motedeck_device_discovery)
target_link_libraries(motedeck_device_discovery PUBLIC motedeck_config PRIVATE motedeck_core)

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
    platform/windows/process/known_peer.cpp
    platform/windows/process/known_peer.h
    platform/windows/process_identity.cpp
    platform/windows/process_identity.h
)
motedeck_configure_library(motedeck_windows)
target_link_libraries(motedeck_windows PRIVATE motedeck_common kernel32 shell32 ole32 wtsapi32 advapi32)

add_library(motedeck_ui STATIC
    platform/windows/ui/appearance_file.cpp
    platform/windows/ui/appearance_file.h
    platform/windows/ui/appearance_thread.cpp
    platform/windows/ui/appearance_thread.h
    ui/main_window.cpp
    ui/main_window.h
    ui/selection_combo_box.cpp
    ui/selection_combo_box.h
    ui/shell/appearance_read_task.cpp
    ui/shell/appearance_read_task.h
    ui/shell/appearance_source.cpp
    ui/shell/appearance_source.h
    ui/shell/shell_startup.cpp
    ui/shell/shell_startup.h
    ui/style_source.cpp
    ui/style_source.h
    ui/theme_controller.cpp
    ui/theme_controller.h
    ui/widget_arguments.cpp
    ui/widget_arguments.h
    ../resources/motedeck_styles.qrc
)
motedeck_configure_library(motedeck_ui)
motedeck_configure_styles(motedeck_ui)
set_target_properties(motedeck_ui PROPERTIES AUTOMOC ON AUTORCC ON)
target_link_libraries(motedeck_ui PUBLIC Qt5::Widgets PRIVATE kernel32)

add_library(motedeck_translations STATIC
    app/resources/application_key_index.cpp
    app/resources/application_key_index.h
    app/resources/catalog_guard.cpp
    app/resources/catalog_guard.h
    app/resources/catalog_loader.cpp
    app/resources/catalog_loader.h
    app/resources/catalog_source.cpp
    app/resources/catalog_source.h
    app/resources/resource_notice.h
    app/resources/text.h
    app/resources/translation_session.cpp
    app/resources/translation_session.h
)
motedeck_configure_library(motedeck_translations)
set_target_properties(motedeck_translations PROPERTIES AUTOMOC ON)
target_compile_definitions(motedeck_translations PRIVATE "MOTEDECK_BUILD_LANGUAGE=\"${MOTEDECK_DEFAULT_LANGUAGE}\"")
target_link_libraries(motedeck_translations PUBLIC Qt5::Core PRIVATE kernel32)

set(catalog_tools_dir "${CMAKE_CURRENT_SOURCE_DIR}/../tools/translations")
add_executable(motedeck_catalog_keys EXCLUDE_FROM_ALL
    "${catalog_tools_dir}/catalog_keys.cpp"
    "${catalog_tools_dir}/ts_catalog.cpp"
)
motedeck_configure_target(motedeck_catalog_keys)
target_link_libraries(motedeck_catalog_keys PRIVATE Qt5::Core)
set_target_properties(motedeck_catalog_keys PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tools/$<CONFIG>")

function(motedeck_generate_catalog_keys target input output)
    get_filename_component(output_dir "${output}" DIRECTORY)
    set(catalog_tools_dir "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../tools/translations")
    set(key_script "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/app/resources/GenerateCatalogKeys.cmake")
    add_custom_command(OUTPUT "${output}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${output_dir}"
        COMMAND "${CMAKE_COMMAND}" "-Dqt_bin=${qt_prefix}/bin" "-Dgenerator=$<TARGET_FILE:motedeck_catalog_keys>"
            "-Dinput=${input}" "-Doutput=${output}" -P "${key_script}"
        DEPENDS motedeck_catalog_keys "${input}" "${key_script}"
            "${catalog_tools_dir}/catalog_keys.cpp" "${catalog_tools_dir}/ts_catalog.cpp"
            "${catalog_tools_dir}/ts_catalog.h"
        VERBATIM
    )
    add_custom_target(${target} DEPENDS "${output}")
endfunction()

if(MOTEDECK_DEFAULT_LANGUAGE STREQUAL "zh_CN")
    set(catalog_keys_dir "${CMAKE_CURRENT_BINARY_DIR}/catalog-keys/$<CONFIG>")
    motedeck_generate_catalog_keys(motedeck_production_catalog_keys
        "${motedeck_ts}" "${catalog_keys_dir}/application_catalog_keys.h")
    add_dependencies(motedeck_translations motedeck_production_catalog_keys)
    target_include_directories(motedeck_translations PRIVATE "${catalog_keys_dir}")
    target_compile_definitions(motedeck_translations PRIVATE MOTEDECK_HAS_APPLICATION_KEYS)
endif()

add_library(motedeck_process_translations STATIC
    app/process/translation_preparation.cpp
    app/process/translation_preparation.h
)
motedeck_configure_library(motedeck_process_translations)
target_link_libraries(motedeck_process_translations PUBLIC motedeck_translations PRIVATE Qt5::Core)

add_library(motedeck_process STATIC
    app/process/bridge_confirmation.h
    app/process/entry.cpp
    app/process/entry.h
    app/process/entry_diagnostics.cpp
    app/process/entry_diagnostics.h
    app/process/entry_host.cpp
    app/process/entry_host.h
    app/process/ipc_log_adapter.cpp
    app/process/ipc_log_adapter.h
    app/process/role_runtime.cpp
    app/process/role_runtime.h
)
motedeck_configure_library(motedeck_process)
target_link_libraries(motedeck_process PUBLIC motedeck_common motedeck_ipc PRIVATE motedeck_windows Qt5::Core)

function(motedeck_add_entry role source)
    set(target motedeck_entry_${role})
    add_library(${target} OBJECT "${source}")
    motedeck_configure_target(${target})
    target_link_libraries(${target} PRIVATE motedeck_process Qt5::Core ${ARGN})
endfunction()

motedeck_add_entry(widget app/widget_main.cpp motedeck_ui motedeck_process_translations)
target_sources(motedeck_entry_widget PRIVATE app/widget_query.cpp app/widget_query.h)
motedeck_add_entry(service app/service_main.cpp motedeck_services motedeck_buttons motedeck_process_translations)
target_sources(motedeck_entry_service PRIVATE app/service_status.cpp app/service_status.h)
motedeck_add_entry(receiver receiver/main.cpp)

add_executable(MoteDeckWidget WIN32 $<TARGET_OBJECTS:motedeck_entry_widget> app/process/entry_factory.cpp)
target_sources(MoteDeckWidget PRIVATE app/process/translation_factory.cpp)
motedeck_configure_program(MoteDeckWidget)
target_link_libraries(MoteDeckWidget PRIVATE
    motedeck_core motedeck_windows motedeck_ipc Qt5::Core motedeck_ui motedeck_process motedeck_common
    motedeck_process_translations
)

add_executable(MoteDeckService WIN32 $<TARGET_OBJECTS:motedeck_entry_service> app/process/entry_factory.cpp)
target_sources(MoteDeckService PRIVATE app/process/translation_factory.cpp)
motedeck_configure_program(MoteDeckService)
target_link_libraries(MoteDeckService PRIVATE
    motedeck_core motedeck_windows motedeck_ipc Qt5::Core motedeck_services motedeck_buttons
    motedeck_process motedeck_common
    motedeck_process_translations
)

add_executable(MoteDeckReceiver WIN32 $<TARGET_OBJECTS:motedeck_entry_receiver> app/process/entry_factory.cpp)
motedeck_configure_program(MoteDeckReceiver)
target_link_libraries(MoteDeckReceiver PRIVATE
    motedeck_core motedeck_windows motedeck_ipc Qt5::Core motedeck_process motedeck_common
)

add_subdirectory(watchdog)
