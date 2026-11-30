# Checks that the shards of a test executable run every case once: cmake -DPROGRAM=<file> -DARGUMENT=<filter>
# -DSHARDS=<count> -P check_shards.cmake. The cases that the shards list (--dwe-shard=<index>/<count>), put together,
# must be the cases that the whole executable lists with the same filter, each one once.

# The names that PROGRAM lists, sorted, one per line. CMake splits lists at ; and keeps [ ] groups together, so those
# characters are swapped for markers while sorting.
function(_listed_cases out)
    execute_process(COMMAND "${PROGRAM}" "${ARGUMENT}" --list-test-cases --no-colors ${ARGN}
        RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "${PROGRAM} ${ARGN} --list-test-cases exited with '${result}':\n${output}${error}")
    endif()
    string(REPLACE ";" "<semicolon>" output "${output}")
    string(REPLACE "[" "<open>" output "${output}")
    string(REPLACE "]" "<close>" output "${output}")
    string(REPLACE "\n" ";" lines "${output}")
    list(FILTER lines EXCLUDE REGEX "^(<open>doctest<close>.*|=+|)$")
    set(${out} ${lines} PARENT_SCOPE)
endfunction()

_listed_cases(whole)
list(LENGTH whole count)
if(count EQUAL 0)
    message(FATAL_ERROR "${PROGRAM} lists no case")
endif()
set(sharded "")
foreach(shard RANGE 1 ${SHARDS})
    _listed_cases(cases --dwe-shard=${shard}/${SHARDS})
    list(APPEND sharded ${cases})
endforeach()
list(SORT whole)
list(SORT sharded)
if(NOT whole STREQUAL sharded)
    list(JOIN whole "\n" whole)
    list(JOIN sharded "\n" sharded)
    message(FATAL_ERROR "the ${SHARDS} shards of ${PROGRAM} do not run each case once.\n"
        "Every case:\n${whole}\nThe shards' cases:\n${sharded}")
endif()
message(STATUS "the ${SHARDS} shards run the ${count} cases once each")
