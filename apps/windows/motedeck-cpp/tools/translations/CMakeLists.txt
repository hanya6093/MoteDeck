set(resources_dir "${CMAKE_CURRENT_SOURCE_DIR}/../../src/app/resources")
add_executable(motedeck_catalog_check EXCLUDE_FROM_ALL
    main.cpp
    ts_catalog.cpp
    ts_catalog.h
    "${resources_dir}/catalog_guard.cpp"
    "${resources_dir}/catalog_guard.h"
)
motedeck_configure_target(motedeck_catalog_check)
target_include_directories(motedeck_catalog_check PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../src")
target_link_libraries(motedeck_catalog_check PRIVATE Qt5::Core)
set_target_properties(motedeck_catalog_check PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tools/$<CONFIG>"
)
