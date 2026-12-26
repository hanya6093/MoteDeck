if(NOT CMAKE_PREFIX_PATH)
    message(FATAL_ERROR "Set the first CMAKE_PREFIX_PATH entry to the Qt 5.13.2 MSVC x64 installation prefix.")
endif()
list(GET CMAKE_PREFIX_PATH 0 qt_first_prefix)
file(REAL_PATH "${qt_first_prefix}" qt_prefix BASE_DIRECTORY "${CMAKE_SOURCE_DIR}")
if(NOT qt_first_prefix OR NOT IS_DIRECTORY "${qt_prefix}"
        OR NOT EXISTS "${qt_prefix}/lib/cmake/Qt5/Qt5Config.cmake")
    message(FATAL_ERROR "The first CMAKE_PREFIX_PATH entry must contain lib/cmake/Qt5/Qt5Config.cmake: '${qt_first_prefix}'.")
endif()

function(motedeck_require_qt_path path expected description)
    file(REAL_PATH "${path}" resolved_path BASE_DIRECTORY "${CMAKE_SOURCE_DIR}")
    if(NOT EXISTS "${resolved_path}")
        message(FATAL_ERROR "${description} is missing at '${path}'. Expected '${expected}'.")
    endif()
    string(TOLOWER "${resolved_path}" resolved_key)
    string(TOLOWER "${expected}" expected_key)
    if(NOT resolved_key STREQUAL expected_key)
        message(FATAL_ERROR "${description} resolves to '${resolved_path}'. Expected '${expected}'. Use the intended Qt prefix and a fresh build directory.")
    endif()
endfunction()

set(qt_packages Qt5 Qt5Core Qt5Gui Qt5Widgets)
foreach(package IN LISTS qt_packages)
    set(package_dir "${qt_prefix}/lib/cmake/${package}")
    if(DEFINED ${package}_DIR)
        motedeck_require_qt_path("${${package}_DIR}" "${package_dir}" "${package}_DIR")
    endif()
    set(${package}_DIR "${package_dir}")
endforeach()

find_package(Qt5 5.13.2 EXACT CONFIG REQUIRED COMPONENTS Core Gui Widgets
    PATHS "${qt_prefix}/lib/cmake/Qt5" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH
)

foreach(package IN LISTS qt_packages)
    motedeck_require_qt_path("${${package}_CONFIG}"
        "${qt_prefix}/lib/cmake/${package}/${package}Config.cmake" "${package} package config"
    )
    if(NOT "${${package}_VERSION}" STREQUAL "5.13.2")
        message(FATAL_ERROR "${package} version '${${package}_VERSION}' does not match 5.13.2.")
    endif()
    if(NOT package STREQUAL "Qt5" AND NOT "${${package}_VERSION_STRING}" STREQUAL "5.13.2")
        message(FATAL_ERROR "${package} version string '${${package}_VERSION_STRING}' does not match 5.13.2.")
    endif()
endforeach()

get_target_property(qt_core_includes Qt5::Core INTERFACE_INCLUDE_DIRECTORIES)
set(qt_expected_mkspec "${qt_prefix}/mkspecs/win32-msvc")
string(TOLOWER "${qt_expected_mkspec}" qt_expected_mkspec_key)
set(qt_msvc_mkspec_found FALSE)
foreach(include_dir IN LISTS qt_core_includes)
    if(IS_DIRECTORY "${include_dir}")
        file(REAL_PATH "${include_dir}" resolved_include)
        string(TOLOWER "${resolved_include}" resolved_include_key)
        if(resolved_include_key STREQUAL qt_expected_mkspec_key)
            set(qt_msvc_mkspec_found TRUE)
            break()
        endif()
    endif()
endforeach()
if(NOT qt_msvc_mkspec_found)
    message(FATAL_ERROR "Qt5::Core must include the MSVC mkspec at '${qt_expected_mkspec}'.")
endif()

get_target_property(qt_moc Qt5::moc IMPORTED_LOCATION)
motedeck_require_qt_path("${qt_moc}" "${qt_prefix}/bin/moc.exe" "Qt5::moc")

message(STATUS "Qt ${Qt5_VERSION} MSVC x64 prefix: ${qt_prefix}")
foreach(configuration IN ITEMS Debug Release)
    string(TOUPPER "${configuration}" config_property)

    # Link the same imported configuration whose library paths are checked below.
    set_property(TARGET Qt5::Core Qt5::Gui Qt5::Widgets Qt5::WinMain
        PROPERTY "MAP_IMPORTED_CONFIG_${config_property}" "${configuration}"
    )

    set(debug_suffix "")
    if(configuration STREQUAL "Debug")
        set(debug_suffix "d")
    endif()

    foreach(component IN ITEMS Core Gui Widgets)
        set(qt_target "Qt5::${component}")
        set(library_name "Qt5${component}${debug_suffix}")
        get_target_property(import_library ${qt_target} "IMPORTED_IMPLIB_${config_property}")
        get_target_property(runtime_library ${qt_target} "IMPORTED_LOCATION_${config_property}")
        motedeck_require_qt_path("${import_library}" "${qt_prefix}/lib/${library_name}.lib"
            "${qt_target} ${configuration} import library"
        )
        motedeck_require_qt_path("${runtime_library}" "${qt_prefix}/bin/${library_name}.dll"
            "${qt_target} ${configuration} runtime library"
        )
        message(STATUS "Qt ${configuration} ${qt_target}: ${library_name}.lib, ${library_name}.dll")
    endforeach()

    get_target_property(winmain_library Qt5::WinMain "IMPORTED_LOCATION_${config_property}")
    motedeck_require_qt_path("${winmain_library}" "${qt_prefix}/lib/qtmain${debug_suffix}.lib"
        "Qt5::WinMain ${configuration} library"
    )
    message(STATUS "Qt ${configuration} Qt5::WinMain: qtmain${debug_suffix}.lib")
endforeach()

function(motedeck_verify_qt_link configuration result)
    set(CMAKE_TRY_COMPILE_CONFIGURATION "${configuration}")
    set(CMAKE_TRY_COMPILE_TARGET_TYPE EXECUTABLE)
    unset(${result} CACHE)
    try_compile(${result}
        "${CMAKE_CURRENT_BINARY_DIR}/qt-link-probe/${configuration}"
        "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/qt_link_probe.cpp"
        LINK_LIBRARIES Qt5::Core Qt5::Gui Qt5::Widgets
        CXX_STANDARD 17
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
        OUTPUT_VARIABLE probe_output
    )
    if(NOT ${result})
        message(FATAL_ERROR "Qt ${configuration} link probe failed. MSVC x64 and Qt 5.13.2 are required.\n${probe_output}")
    endif()
    unset(${result} CACHE)
    message(STATUS "Qt ${configuration} MSVC x64 link probe passed")
endfunction()

motedeck_verify_qt_link(Debug mote_qt_debug_links)
motedeck_verify_qt_link(Release mote_qt_release_links)
