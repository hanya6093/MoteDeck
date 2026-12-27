set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
include(cmake/VerifyQt.cmake)

function(motedeck_configure_target target)
    set_target_properties(${target} PROPERTIES
        CXX_STANDARD 17
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
        COMPILE_PDB_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/compile-symbols/${target}/$<CONFIG>"
    )
    target_compile_options(${target} PRIVATE /utf-8 /W4 "$<$<CONFIG:Release>:/Zi>")
endfunction()

function(motedeck_configure_library target)
    motedeck_configure_target(${target})
    target_compile_features(${target} PUBLIC cxx_std_17)
    target_include_directories(${target} PUBLIC "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/src")
    set_target_properties(${target} PROPERTIES
        ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib/$<CONFIG>"
    )
endfunction()

function(motedeck_configure_program target)
    motedeck_configure_target(${target})
    target_link_options(${target} PRIVATE
        "$<$<CONFIG:Release>:/DEBUG:FULL;/OPT:REF;/OPT:ICF;/INCREMENTAL:NO>"
    )
    set_target_properties(${target} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<CONFIG>"
        PDB_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/symbols/$<CONFIG>"
        PDB_NAME "${target}"
    )
endfunction()

include(cmake/Translations.cmake)
include(cmake/Styles.cmake)
add_subdirectory(src)

if(TARGET motedeck_stage_translations)
    add_dependencies(MoteDeckWidget motedeck_stage_translations)
    add_dependencies(MoteDeckService motedeck_stage_translations)
endif()

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

file(GENERATE OUTPUT "${motedeck_language_stamp}" CONTENT "${MOTEDECK_DEFAULT_LANGUAGE}")
