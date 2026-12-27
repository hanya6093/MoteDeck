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
target_link_libraries(motedeck_core_tests PRIVATE
    GTest::gtest_main motedeck_core motedeck_ipc motedeck_services
)

motedeck_add_test(motedeck_buttons_tests buttons_tests.cpp buttons.)
target_link_libraries(motedeck_buttons_tests PRIVATE GTest::gtest_main motedeck_buttons)

motedeck_add_test(motedeck_ui_tests ui_tests.cpp ui.)
target_sources(motedeck_ui_tests PRIVATE theme_tests.cpp)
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
