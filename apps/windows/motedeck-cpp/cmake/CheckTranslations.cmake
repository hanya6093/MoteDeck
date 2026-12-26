cmake_minimum_required(VERSION 3.24.2)

set(ENV{PATH} "${qt_bin};$ENV{PATH}")
if(mode STREQUAL "preflight")
    execute_process(
        COMMAND "${checker}" --preflight "${source_ts}" "${application_qm}" "${standard_qm}"
        COMMAND_ERROR_IS_FATAL ANY
    )
    return()
endif()
if(NOT mode STREQUAL "check" AND NOT mode STREQUAL "update")
    message(FATAL_ERROR "Unknown translation operation '${mode}'.")
endif()

function(extract_translations output result_var)
    execute_process(
        COMMAND "${lupdate}" ${lupdate_options} "${source_dir}" -ts "${output}"
        RESULT_VARIABLE status
        OUTPUT_VARIABLE stdout
        ERROR_VARIABLE stderr
    )
    string(STRIP "${stdout}" stdout)
    string(STRIP "${stderr}" stderr)
    string(LENGTH "${stdout}" stdout_length)
    string(LENGTH "${stderr}" stderr_length)
    if(NOT status STREQUAL "0" OR stdout_length GREATER 0 OR stderr_length GREATER 0)
        set(status "lupdate exit status ${status}; stdout: [${stdout}]; stderr: [${stderr}]")
    elseif(NOT EXISTS "${output}" OR IS_DIRECTORY "${output}")
        set(status "lupdate did not produce a TS at '${output}'")
    else()
        file(READ "${output}" probe LIMIT 1 HEX)
        string(LENGTH "${probe}" probe_length)
        if(probe_length EQUAL 0)
            set(status "lupdate produced an empty TS at '${output}'")
        endif()
    endif()
    set(${result_var} "${status}" PARENT_SCOPE)
endfunction()

file(MAKE_DIRECTORY "${check_root}")
file(REAL_PATH "${check_root}" resolved_check_root)
while(TRUE)
    string(RANDOM LENGTH 32 ALPHABET 0123456789abcdef check_id)
    set(check_dir "${resolved_check_root}/${check_id}")
    if(NOT EXISTS "${check_dir}")
        break()
    endif()
endwhile()
file(MAKE_DIRECTORY "${check_dir}")
set(reference_ts "${check_dir}/reference.ts")
set(reference_qm "${check_dir}/reference.qm")
set(snapshot_ts "${check_dir}/snapshot.ts")
set(candidate_ts "${check_dir}/candidate.ts")

set(result "0")
if(mode STREQUAL "update")
    set(step "source TS snapshot")
    file(COPY_FILE "${source_ts}" "${snapshot_ts}" RESULT result)
endif()
if(result STREQUAL "0")
    set(step "source extraction")
    extract_translations("${reference_ts}" result)
endif()
if(result STREQUAL "0" AND mode STREQUAL "check")
    set(step "reference QM generation")
    execute_process(
        COMMAND "${lrelease}" ${lrelease_options} "${source_ts}" -qm "${reference_qm}"
        RESULT_VARIABLE result
    )
    if(result STREQUAL "0" AND NOT EXISTS "${reference_qm}")
        set(result "lrelease did not produce a reference QM")
    endif()
endif()
if(result STREQUAL "0" AND mode STREQUAL "check")
    set(step "catalog inspection")
    set(standard_argument)
    if(NOT standard_qm STREQUAL "")
        list(APPEND standard_argument "${standard_qm}")
    endif()
    execute_process(
        COMMAND "${checker}" --check "${reference_ts}" "${source_ts}"
            "${application_qm}" "${reference_qm}" ${standard_argument}
        RESULT_VARIABLE result
    )
endif()
if(result STREQUAL "0" AND mode STREQUAL "update")
    set(step "candidate TS copy")
    file(COPY_FILE "${snapshot_ts}" "${candidate_ts}" RESULT result)
    if(result STREQUAL "0")
        set(step "translation merge extraction")
        extract_translations("${candidate_ts}" result)
    endif()
    if(result STREQUAL "0")
        set(step "candidate TS validation and publication")
        execute_process(
            COMMAND "${checker}" --publish-update
                "${reference_ts}" "${snapshot_ts}" "${candidate_ts}" "${source_ts}"
            RESULT_VARIABLE result
        )
    endif()
endif()

file(REAL_PATH "${check_dir}" resolved_check_dir)
cmake_path(IS_PREFIX resolved_check_root "${resolved_check_dir}" NORMALIZE inside_check_root)
if(inside_check_root AND resolved_check_dir STREQUAL check_dir)
    execute_process(COMMAND "${CMAKE_COMMAND}" -E rm -rf "${resolved_check_dir}" ERROR_QUIET)
endif()
if(NOT result STREQUAL "0")
    message(FATAL_ERROR "Translation ${step} failed: ${result}.")
endif()
