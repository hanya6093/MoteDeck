add_library(motedeck_core STATIC
    core/process_role.cpp
    core/process_role.h
    core/remote_profile.h
)
motedeck_configure_library(motedeck_core)

add_subdirectory(ipc)
add_subdirectory(buttons)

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
    ui/selection_combo_box.cpp
    ui/selection_combo_box.h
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
target_link_libraries(motedeck_ui PUBLIC Qt5::Widgets)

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

add_executable(MoteDeckWidget WIN32 app/widget_main.cpp)
motedeck_configure_program(MoteDeckWidget)
target_link_libraries(MoteDeckWidget PRIVATE
    motedeck_core motedeck_windows motedeck_ipc Qt5::Core motedeck_ui motedeck_translations
)

add_executable(MoteDeckService WIN32 app/service_main.cpp)
motedeck_configure_program(MoteDeckService)
target_link_libraries(MoteDeckService PRIVATE
    motedeck_core motedeck_windows motedeck_ipc Qt5::Core motedeck_services motedeck_buttons motedeck_translations
)

add_executable(MoteDeckReceiver WIN32 receiver/main.cpp)
motedeck_configure_program(MoteDeckReceiver)
target_link_libraries(MoteDeckReceiver PRIVATE
    motedeck_core motedeck_windows motedeck_ipc Qt5::Core
)

add_subdirectory(watchdog)
