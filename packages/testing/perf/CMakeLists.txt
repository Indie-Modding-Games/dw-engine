# The performance budget (apps/docs/guides/perf-budget.md): start to the main menu, the simulator's frame time and the
# memory with 1000 synthetic species, each against main's number in baseline.json. Each runs alone (RUN_SERIAL), so
# other tests do not share its CPU; without Xvfb or lavapipe the start is skipped.
if(BUILD_TESTING AND CMAKE_SYSTEM_NAME STREQUAL "Linux" AND TARGET game AND TARGET sim_cli)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(budget ${CMAKE_CURRENT_SOURCE_DIR}/perf_budget.py)
    set(programs --game $<TARGET_FILE:game> --sim $<TARGET_FILE:sim_cli>
        --stand-in $<TARGET_PROPERTY:sim_cli,DWE_STAND_IN_CONTENT>)
    set(metrics startup sim_frame species_memory)
    # Without optimizations or with sanitizers the numbers say nothing about the game: there the tests take one sample
    # of each metric and compare nothing, so the harness keeps working in every preset.
    if(CMAKE_BUILD_TYPE STREQUAL "Debug" OR DWE_SANITIZERS)
        set(action measure --samples 1)
    else()
        set(action check)
    endif()
    foreach(metric IN LISTS metrics)
        add_test(NAME perf.${metric}
            COMMAND Python3::Interpreter -B ${budget} ${action} ${metric} ${programs}
                --json ${CMAKE_CURRENT_BINARY_DIR}/perf-${metric}.json)
    endforeach()
    list(TRANSFORM metrics PREPEND perf.)
    set_tests_properties(${metrics} PROPERTIES LABELS perf RUN_SERIAL TRUE TIMEOUT 1200
        SKIP_RETURN_CODE ${DWE_SKIPPED_TEST_EXIT_CODE})
endif()
if(BUILD_TESTING AND NOT WIN32)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_test(NAME "perf budget: the verdicts, the calibration and the synthetic species"
        COMMAND Python3::Interpreter -B -m unittest -v test_perf_budget
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    set_tests_properties("perf budget: the verdicts, the calibration and the synthetic species" PROPERTIES LABELS perf)
endif()
