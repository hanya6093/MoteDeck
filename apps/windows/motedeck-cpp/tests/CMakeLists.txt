include(FetchContent)

if(NOT "${FETCHCONTENT_SOURCE_DIR_GOOGLETEST}" STREQUAL "")
    message(FATAL_ERROR "Clear FETCHCONTENT_SOURCE_DIR_GOOGLETEST. Use MOTEDECK_GTEST_ARCHIVE to supply the pinned GoogleTest archive.")
endif()
if(FETCHCONTENT_FULLY_DISCONNECTED)
    message(FATAL_ERROR "Disable FETCHCONTENT_FULLY_DISCONNECTED to verify the GoogleTest archive. Use MOTEDECK_GTEST_ARCHIVE for an offline build.")
endif()

set(MOTEDECK_GTEST_ARCHIVE "" CACHE FILEPATH "Path to the pinned GoogleTest v1.14.0 source archive")
set(googletest_archive "https://github.com/google/googletest/archive/refs/tags/v1.14.0.tar.gz")
set(googletest_sha256 "8ad598c73ad796e0d8280b082cebd82a630d73e73cd3c70057938a6501bba5d7")
if(NOT MOTEDECK_GTEST_ARCHIVE STREQUAL "")
    file(REAL_PATH "${MOTEDECK_GTEST_ARCHIVE}" googletest_archive BASE_DIRECTORY "${CMAKE_SOURCE_DIR}")
    if(NOT EXISTS "${googletest_archive}" OR IS_DIRECTORY "${googletest_archive}")
        message(FATAL_ERROR "The local GoogleTest archive does not exist or is not a file: '${MOTEDECK_GTEST_ARCHIVE}'.")
    endif()
    file(SHA256 "${googletest_archive}" local_archive_sha256)
    if(NOT local_archive_sha256 STREQUAL googletest_sha256)
        message(FATAL_ERROR "The local GoogleTest archive SHA-256 does not match the pinned v1.14.0 archive: '${MOTEDECK_GTEST_ARCHIVE}'.")
    endif()
endif()

set(BUILD_SHARED_LIBS OFF)
set(gtest_force_shared_crt ON CACHE BOOL "Use the shared MSVC runtime for GoogleTest" FORCE)
set(BUILD_GMOCK OFF CACHE BOOL "Build GoogleMock" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "Install GoogleTest" FORCE)

FetchContent_Declare(googletest
    URL "${googletest_archive}"
    URL_HASH "SHA256=${googletest_sha256}"
    DOWNLOAD_EXTRACT_TIMESTAMP FALSE
)

# Populate the declared archive directly so a dependency provider cannot substitute a package.
FetchContent_Populate(googletest)
add_subdirectory("${googletest_SOURCE_DIR}" "${googletest_BINARY_DIR}")

include(GoogleTest)

function(motedeck_add_test target source prefix)
    add_executable(${target} "${source}")
    motedeck_configure_target(${target})
    set_target_properties(${target} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests/$<CONFIG>"
    )
    gtest_discover_tests(${target}
        TEST_PREFIX "${prefix}"
        DISCOVERY_MODE PRE_TEST
        DISCOVERY_TIMEOUT 30
        PROPERTIES TIMEOUT 30
    )
endfunction()

motedeck_add_test(motedeck_core_tests core_tests.cpp core.)
target_sources(motedeck_core_tests PRIVATE
    ipc/ipc_test_main.cpp
    ipc/pipe_fixtures.h
    ipc/pipe_codec_tests.cpp
    ipc/pipe_session_tests.cpp
    ipc/windows_pipe_factory.cpp
    ipc/windows_pipe_factory.h
    ipc/windows_pipe_tests.cpp
    ipc/windows_resource_observation.cpp
    ipc/windows_resource_observation.h
)
target_link_libraries(motedeck_core_tests PRIVATE
    GTest::gtest motedeck_core motedeck_ipc motedeck_services kernel32 advapi32 bcrypt
)

motedeck_add_test(motedeck_buttons_tests buttons_tests.cpp buttons.)
target_link_libraries(motedeck_buttons_tests PRIVATE GTest::gtest_main motedeck_buttons)

motedeck_add_test(motedeck_ui_tests ui_tests.cpp ui.)
target_sources(motedeck_ui_tests PRIVATE theme_tests.cpp)
target_sources(motedeck_ui_tests PRIVATE
    ui/shell_appearance_tests.cpp
    ui/standalone_widget_session.cpp
    ui/standalone_widget_session.h
)
set_target_properties(motedeck_ui_tests PROPERTIES AUTOMOC ON)
target_compile_definitions(motedeck_ui_tests PRIVATE
    "MOTEDECK_TEST_LANGUAGE=\"${MOTEDECK_DEFAULT_LANGUAGE}\""
    "MOTEDECK_TEST_CONFIGURATION=\"$<CONFIG>\""
)
target_link_libraries(motedeck_ui_tests PRIVATE GTest::gtest motedeck_ui motedeck_translations)

motedeck_add_test(motedeck_resources_tests resources/catalog_tests.cpp resources.)
target_sources(motedeck_resources_tests PRIVATE resources/translation_session_tests.cpp resources/exact_key_tests.cpp)
target_compile_definitions(motedeck_resources_tests PRIVATE "MOTEDECK_TEST_LANGUAGE=\"${MOTEDECK_DEFAULT_LANGUAGE}\"")
target_link_libraries(motedeck_resources_tests PRIVATE GTest::gtest motedeck_translations)
configure_file(resources/catalog_expectations.tsv "${CMAKE_BINARY_DIR}/tests/catalog_expectations.tsv" COPYONLY)
add_custom_target(motedeck_deployed_pair_expectations
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/tests/$<CONFIG>"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/catalog_expectations.tsv"
        "${CMAKE_BINARY_DIR}/tests/$<CONFIG>/catalog_expectations.tsv"
    VERBATIM
)
add_dependencies(motedeck_resources_tests motedeck_deployed_pair_expectations)

set(catalog_fixture_sources "${CMAKE_CURRENT_SOURCE_DIR}/resources/keys")
set(catalog_fixtures "${CMAKE_BINARY_DIR}/tests/$<CONFIG>/key-fixtures")
motedeck_generate_catalog_keys(motedeck_fixture_catalog_keys "${catalog_fixture_sources}/full.ts"
    "${catalog_fixtures}/fixture_catalog_keys.h")
target_include_directories(motedeck_resources_tests PRIVATE "${catalog_fixtures}")
add_dependencies(motedeck_resources_tests motedeck_fixture_catalog_keys)

set(fixture_qms)
foreach(fixture IN ITEMS full no-action no-default no-first no-second explicit-sibling)
    set(input "${catalog_fixture_sources}/${fixture}.ts")
    set(qm "${catalog_fixtures}/${fixture}.qm")
    add_custom_command(OUTPUT "${qm}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${catalog_fixtures}"
        COMMAND "$<TARGET_FILE:Qt5::lrelease>" ${motedeck_lrelease_options} "${input}" -qm "${qm}"
        DEPENDS "$<TARGET_FILE:Qt5::lrelease>" "${input}"
        VERBATIM
    )
    list(APPEND fixture_qms "${qm}")
endforeach()
add_custom_target(motedeck_catalog_fixtures DEPENDS ${fixture_qms})
add_dependencies(motedeck_resources_tests motedeck_catalog_fixtures)
configure_file(resources/keys/expectations.tsv "${CMAKE_BINARY_DIR}/tests/key_expectations.tsv" COPYONLY)

if(TARGET motedeck_stage_translations)
    add_dependencies(motedeck_resources_tests motedeck_stage_translations)
    add_dependencies(motedeck_ui_tests motedeck_stage_translations)
endif()

add_library(motedeck_diagnostics_guard_observer OBJECT
    ../src/common/diagnostics/qt_log_bridge.cpp
    ../src/common/diagnostics/qt_log_guard_observation.h
)
motedeck_configure_target(motedeck_diagnostics_guard_observer)
target_compile_definitions(motedeck_diagnostics_guard_observer PRIVATE MOTEDECK_TEST_QT_GUARD_OBSERVATION)
target_link_libraries(motedeck_diagnostics_guard_observer PRIVATE motedeck_common Qt5::Core)

motedeck_add_test(motedeck_diagnostics_tests diagnostics/process_logs_tests.cpp diagnostics.)
target_sources(motedeck_diagnostics_tests PRIVATE
    diagnostics/fixtures.cpp diagnostics/fixtures.h diagnostics/qt_guard_tests.cpp diagnostics/revision_tests.cpp
    diagnostics/recovery_tests.cpp
)
target_sources(motedeck_diagnostics_tests PRIVATE $<TARGET_OBJECTS:motedeck_diagnostics_guard_observer>)
target_compile_definitions(motedeck_diagnostics_tests PRIVATE MOTEDECK_TEST_QT_GUARD_OBSERVATION)
target_link_libraries(motedeck_diagnostics_tests PRIVATE GTest::gtest motedeck_common motedeck_windows Qt5::Core)

motedeck_add_test(motedeck_config_tests config/documents_tests.cpp config.)
target_sources(motedeck_config_tests PRIVATE
    config/changes_tests.cpp
    config/fixture.cpp
    config/fixture.h
    config/mapping_tests.cpp
    config/profiles_tests.cpp
    config/protection_tests.cpp
    config/records_tests.cpp
    config/voice_tests.cpp
)
target_link_libraries(motedeck_config_tests PRIVATE GTest::gtest_main motedeck_config Qt5::Core)

add_library(motedeck_process_fixture STATIC diagnostics/fixtures.cpp process/fixture_markers.cpp)
motedeck_configure_target(motedeck_process_fixture)
target_include_directories(motedeck_process_fixture PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(motedeck_process_fixture PUBLIC motedeck_common Qt5::Core PRIVATE motedeck_windows)

add_library(motedeck_process_channel_fixture STATIC
    process/channel_fixture.cpp
    process/launch.cpp
    ipc/windows_pipe_factory.cpp
    ipc/windows_resource_observation.cpp
)
motedeck_configure_target(motedeck_process_channel_fixture)
target_compile_definitions(motedeck_process_channel_fixture PRIVATE "MOTEDECK_TEST_QT_PREFIX=L\"${qt_prefix}\"")
target_link_libraries(motedeck_process_channel_fixture PRIVATE
    motedeck_process_fixture motedeck_process motedeck_windows Qt5::Core kernel32 advapi32 bcrypt
)

if(TARGET motedeck_stage_translations)
    set(process_catalog_commands)
    set(test_catalog_dir "${CMAKE_BINARY_DIR}/tests/$<CONFIG>/translations")
    foreach(folder IN ITEMS process process-guard)
        set(destination "${CMAKE_BINARY_DIR}/tests/$<CONFIG>/${folder}/translations")
        list(APPEND process_catalog_commands
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${destination}"
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "${test_catalog_dir}/motedeck_zh_CN.qm" "${test_catalog_dir}/qt_zh_CN.qm" "${destination}"
            COMMAND "${CMAKE_COMMAND}" -E compare_files
                "${test_catalog_dir}/motedeck_zh_CN.qm" "${destination}/motedeck_zh_CN.qm"
            COMMAND "${CMAKE_COMMAND}" -E compare_files
                "${test_catalog_dir}/qt_zh_CN.qm" "${destination}/qt_zh_CN.qm"
        )
    endforeach()
    add_custom_target(motedeck_stage_process_translations ${process_catalog_commands} VERBATIM)
    add_dependencies(motedeck_stage_process_translations motedeck_stage_translations)
endif()

function(motedeck_add_process_images role program)
    foreach(variant IN ITEMS process guard)
        set(target motedeck_${variant}_${role})
        add_executable(${target} WIN32
            $<TARGET_OBJECTS:motedeck_entry_${role}>
            process/entry_factory.cpp process/fixture_child.cpp process/fixture_log_platform.cpp
        )
        motedeck_configure_program(${target})
        target_compile_definitions(${target} PRIVATE "MOTEDECK_TEST_QT_PREFIX=L\"${qt_prefix}\"")
        target_link_libraries(${target} PRIVATE
            motedeck_process_fixture motedeck_process motedeck_common motedeck_core motedeck_windows
            motedeck_ipc Qt5::Core kernel32 ${ARGN}
        )
        if(role STREQUAL "widget" OR role STREQUAL "service")
            target_sources(${target} PRIVATE process/translation_fixture.cpp)
            target_link_libraries(${target} PRIVATE motedeck_process_translations)
            add_dependencies(${target} motedeck_deployed_pair_expectations)
            if(TARGET motedeck_stage_process_translations)
                add_dependencies(${target} motedeck_stage_process_translations)
            endif()
            if(role STREQUAL "widget")
                target_compile_definitions(${target} PRIVATE MOTEDECK_FIXTURE_WIDGET)
            else()
                target_compile_definitions(${target} PRIVATE MOTEDECK_FIXTURE_SERVICE)
                target_include_directories(${target} PRIVATE "${catalog_fixtures}")
                add_dependencies(${target} motedeck_fixture_catalog_keys motedeck_catalog_fixtures)
            endif()
        endif()
        if(variant STREQUAL "guard")
            set(folder process-guard)
            target_sources(${target} PRIVATE
                process/guard_boundary.cpp $<TARGET_OBJECTS:motedeck_diagnostics_guard_observer>
            )
        else()
            set(folder process)
            target_sources(${target} PRIVATE process/entry_boundary.cpp)
            target_link_libraries(${target} PRIVATE motedeck_process_channel_fixture)
        endif()
        set_target_properties(${target} PROPERTIES
            OUTPUT_NAME "${program}"
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests/$<CONFIG>/${folder}"
            PDB_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests/$<CONFIG>/${folder}/symbols"
        )
        add_dependencies(motedeck_process_tests ${target})
    endforeach()
endfunction()

set_source_files_properties(process/guard_boundary.cpp PROPERTIES
    COMPILE_DEFINITIONS MOTEDECK_TEST_QT_GUARD_OBSERVATION
)

add_executable(motedeck_process_tests process/entry_tests.cpp process/channel_tests.cpp)
motedeck_configure_target(motedeck_process_tests)
target_compile_definitions(motedeck_process_tests PRIVATE
    "MOTEDECK_TEST_QT_PREFIX=L\"${qt_prefix}\""
    "MOTEDECK_TEST_LANGUAGE=\"${MOTEDECK_DEFAULT_LANGUAGE}\""
)
target_link_libraries(motedeck_process_tests PRIVATE
    GTest::gtest_main motedeck_process_fixture motedeck_process_channel_fixture
    motedeck_process motedeck_common motedeck_windows Qt5::Core kernel32
)
set_target_properties(motedeck_process_tests PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests/$<CONFIG>")
gtest_discover_tests(motedeck_process_tests
    TEST_PREFIX process.
    DISCOVERY_MODE PRE_TEST
    DISCOVERY_TIMEOUT 30
    PROPERTIES TIMEOUT 60
)

motedeck_add_process_images(widget MoteDeckWidget motedeck_ui)
motedeck_add_process_images(service MoteDeckService motedeck_services motedeck_buttons)
motedeck_add_process_images(receiver MoteDeckReceiver)
motedeck_add_process_images(watchdog MoteDeckWatchdog)

motedeck_add_test(motedeck_config_entity_allocation_tests config/entity_key_allocation_tests.cpp config.)
target_link_libraries(motedeck_config_entity_allocation_tests PRIVATE GTest::gtest_main motedeck_config Qt5::Core)

motedeck_add_test(motedeck_device_discovery_tests device/discovery/catalog_tests.cpp discovery.)
target_sources(motedeck_device_discovery_tests PRIVATE
    device/discovery/allocation.cpp
    device/discovery/allocation.h
    device/discovery/fixtures.h
    device/discovery/privacy_process.cpp
    device/discovery/privacy_process.h
    device/discovery/privacy_tests.cpp
    device/discovery/query_tests.cpp
)
target_link_libraries(motedeck_device_discovery_tests PRIVATE
    GTest::gtest_main motedeck_device_discovery Qt5::Core
)
