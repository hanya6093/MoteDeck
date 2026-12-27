set(MOTEDECK_DEFAULT_LANGUAGE "zh_CN" CACHE STRING "MoteDeck language (zh_CN or en)")
set_property(CACHE MOTEDECK_DEFAULT_LANGUAGE PROPERTY STRINGS zh_CN en)
if(NOT MOTEDECK_DEFAULT_LANGUAGE STREQUAL "zh_CN" AND NOT MOTEDECK_DEFAULT_LANGUAGE STREQUAL "en")
    message(FATAL_ERROR "MOTEDECK_DEFAULT_LANGUAGE must be exactly 'zh_CN' or 'en'.")
endif()

set(motedeck_language_stamp "${CMAKE_CURRENT_BINARY_DIR}/translation-language.txt")
if(EXISTS "${motedeck_language_stamp}")
    file(READ "${motedeck_language_stamp}" motedeck_configured_language)
    if(NOT motedeck_configured_language STREQUAL MOTEDECK_DEFAULT_LANGUAGE)
        message(FATAL_ERROR "This tree was configured for '${motedeck_configured_language}'. Use a fresh build directory for '${MOTEDECK_DEFAULT_LANGUAGE}'.")
    endif()
endif()

set(qt_linguist_dir "${qt_prefix}/lib/cmake/Qt5LinguistTools")
if(DEFINED CACHE{Qt5LinguistTools_DIR})
    motedeck_require_qt_path("$CACHE{Qt5LinguistTools_DIR}" "${qt_linguist_dir}" "cached Qt5LinguistTools_DIR")
endif()
if(DEFINED Qt5LinguistTools_DIR)
    motedeck_require_qt_path("${Qt5LinguistTools_DIR}" "${qt_linguist_dir}" "Qt5LinguistTools_DIR")
endif()
set(Qt5LinguistTools_DIR "${qt_linguist_dir}")
find_package(Qt5LinguistTools 5.13.2 EXACT CONFIG REQUIRED
    PATHS "${qt_linguist_dir}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH
)
motedeck_require_qt_path("${Qt5LinguistTools_CONFIG}"
    "${qt_linguist_dir}/Qt5LinguistToolsConfig.cmake" "Qt5LinguistTools package config"
)
if(NOT Qt5LinguistTools_VERSION STREQUAL "5.13.2")
    message(FATAL_ERROR "Qt5LinguistTools version '${Qt5LinguistTools_VERSION}' does not match 5.13.2.")
endif()

foreach(tool IN ITEMS lupdate lrelease lconvert)
    set(tool_target "Qt5::${tool}")
    set(tool_path "${qt_prefix}/bin/${tool}.exe")
    get_target_property(tool_location ${tool_target} IMPORTED_LOCATION)
    motedeck_require_qt_path("${tool_location}" "${tool_path}" "${tool_target}")
    if(IS_DIRECTORY "${tool_location}")
        message(FATAL_ERROR "${tool_target} must refer to the executable at '${tool_path}'.")
    endif()
    get_target_property(tool_configurations ${tool_target} IMPORTED_CONFIGURATIONS)
    foreach(configuration IN LISTS tool_configurations CMAKE_CONFIGURATION_TYPES CMAKE_BUILD_TYPE)
        string(TOUPPER "${configuration}" config_property)
        get_target_property(configured_location ${tool_target} "IMPORTED_LOCATION_${config_property}")
        if(NOT configured_location STREQUAL "configured_location-NOTFOUND")
            motedeck_require_qt_path("${configured_location}" "${tool_path}" "${tool_target} ${configuration}")
        endif()
    endforeach()
endforeach()
message(STATUS "Qt LinguistTools ${Qt5LinguistTools_VERSION}: ${qt_prefix}/bin (lupdate, lrelease, lconvert)")

set(motedeck_ts "${CMAKE_CURRENT_SOURCE_DIR}/translations/motedeck_zh_CN.ts")
if(NOT EXISTS "${motedeck_ts}" OR IS_DIRECTORY "${motedeck_ts}")
    message(FATAL_ERROR "The MoteDeck source catalog is missing: '${motedeck_ts}'.")
endif()
set(motedeck_qt_qm "")
if(MOTEDECK_DEFAULT_LANGUAGE STREQUAL "zh_CN")
    set(motedeck_qt_qm "${qt_prefix}/translations/qt_zh_CN.qm")
    motedeck_require_qt_path("${motedeck_qt_qm}" "${motedeck_qt_qm}" "Qt Chinese catalog")
    if(IS_DIRECTORY "${motedeck_qt_qm}")
        message(FATAL_ERROR "The Qt Chinese catalog must be a file: '${motedeck_qt_qm}'.")
    endif()
endif()

set(motedeck_translation_sources "${CMAKE_CURRENT_SOURCE_DIR}/src")
set(motedeck_lupdate_options
    -extensions c,cc,cpp,cxx,h,hh,hpp,hxx,ui
    -silent -source-language en -target-language zh_CN -locations none -no-obsolete
    -I "${motedeck_translation_sources}"
)
set(motedeck_lrelease_options -nounfinished -nocompress)

set_source_files_properties("${motedeck_ts}" PROPERTIES
    OUTPUT_LOCATION "${CMAKE_CURRENT_BINARY_DIR}/translations"
)
qt5_add_translation(motedeck_qm_file "${motedeck_ts}" OPTIONS ${motedeck_lrelease_options})
add_custom_command(OUTPUT "${motedeck_qm_file}" APPEND DEPENDS "$<TARGET_FILE:Qt5::lrelease>")
add_custom_target(motedeck_qm DEPENDS "${motedeck_qm_file}")

add_subdirectory(tools/translations)
function(motedeck_add_translation_target target mode)
    add_custom_target(${target}
        COMMAND "${CMAKE_COMMAND}"
            "-Dmode=${mode}"
            "-Dcheck_root=${CMAKE_CURRENT_BINARY_DIR}/translation-check/$<CONFIG>"
            "-Dchecker=$<TARGET_FILE:motedeck_catalog_check>"
            "-Dlupdate=$<TARGET_FILE:Qt5::lupdate>"
            "-Dlrelease=$<TARGET_FILE:Qt5::lrelease>"
            "-Dlupdate_options=${motedeck_lupdate_options}"
            "-Dlrelease_options=${motedeck_lrelease_options}"
            "-Dsource_dir=${motedeck_translation_sources}"
            "-Dsource_ts=${motedeck_ts}"
            "-Dapplication_qm=${motedeck_qm_file}"
            "-Dstandard_qm=${motedeck_qt_qm}"
            "-Dqt_bin=${qt_prefix}/bin"
            -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/CheckTranslations.cmake"
        VERBATIM
    )
    add_dependencies(${target} motedeck_catalog_check)
endfunction()

motedeck_add_translation_target(motedeck_update_translations update)
motedeck_add_translation_target(motedeck_check_translations check)
add_dependencies(motedeck_check_translations motedeck_qm)

if(MOTEDECK_DEFAULT_LANGUAGE STREQUAL "zh_CN")
    set(translation_destinations "${CMAKE_BINARY_DIR}/bin/$<CONFIG>/translations")
    if(BUILD_TESTING)
        list(APPEND translation_destinations "${CMAKE_BINARY_DIR}/tests/$<CONFIG>/translations")
    endif()

    set(stage_commands)
    foreach(destination IN LISTS translation_destinations)
        list(APPEND stage_commands
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${destination}"
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "${motedeck_qm_file}" "${motedeck_qt_qm}" "${destination}"
            COMMAND "${CMAKE_COMMAND}" -E compare_files
                "${motedeck_qm_file}" "${destination}/motedeck_zh_CN.qm"
            COMMAND "${CMAKE_COMMAND}" -E compare_files
                "${motedeck_qt_qm}" "${destination}/qt_zh_CN.qm"
        )
    endforeach()

    add_custom_target(motedeck_stage_translations
        COMMAND "${CMAKE_COMMAND}" -Dmode=preflight
            "-Dchecker=$<TARGET_FILE:motedeck_catalog_check>"
            "-Dsource_ts=${motedeck_ts}"
            "-Dapplication_qm=${motedeck_qm_file}"
            "-Dstandard_qm=${motedeck_qt_qm}"
            "-Dqt_bin=${qt_prefix}/bin"
            -P "${CMAKE_CURRENT_LIST_DIR}/CheckTranslations.cmake"
        ${stage_commands}
        VERBATIM
    )
    add_dependencies(motedeck_stage_translations motedeck_qm motedeck_catalog_check)
endif()
