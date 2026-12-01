cmake_minimum_required(VERSION 3.30)

project(dwe VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# The project uses headers, not C++ modules (ADR 0008): without the scan, no source is preprocessed twice, and the
# compile commands that clang-tidy reads exist right after configuring, before any build.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

include(CTest)
include(tooling/cmake/DweModule.cmake)
# Only dwx and the libraries it reads with, for a device that runs the disc reader but not the game: the Android
# launcher (docs/architecture/android.md).
option(DWE_DWX_ONLY "Build only dwx and the modules it needs" OFF)
if(NOT DWE_DWX_ONLY)
    include(tooling/cmake/DweShaders.cmake)
endif()

if(BUILD_TESTING)
    find_package(doctest CONFIG REQUIRED)
    add_library(dwe_test_main STATIC tests/main.cpp tests/support/src/user_assets.cpp tests/support/src/TestSkip.cpp)
    target_link_libraries(dwe_test_main PUBLIC doctest::doctest)
    # What the tests of every module share (docs/modules/tests/support.md).
    target_include_directories(dwe_test_main PUBLIC ${PROJECT_SOURCE_DIR}/tests/support/include)
    # doctest prints failed comparisons through std::ostream, which libc++ brings in with <string> but the MSVC STL
    # does not: USE_STD_HEADERS makes doctest include <ostream> itself.
    target_compile_definitions(dwe_test_main PUBLIC
        DOCTEST_CONFIG_NO_EXCEPTIONS_BUT_WITH_ALL_ASSERTS DOCTEST_CONFIG_USE_STD_HEADERS)
    dwe_apply_options(dwe_test_main)

    # The guard of tests/main.cpp: an entry whose --test-case filter matches nothing fails, here a truncated name.
    add_executable(dwe_filter_guard_tests tests/filter_guard_tests.cpp)
    target_link_libraries(dwe_filter_guard_tests PRIVATE dwe_test_main)
    dwe_apply_options(dwe_filter_guard_tests)
    dwe_use_utf8(dwe_filter_guard_tests)
    # The repository's own tests, outside every package (scripts/dev.sh --filter repo).
    _dwe_package_targets(repo)
    add_dependencies(pkg_repo_tests dwe_filter_guard_tests)
    set(guarded_case "the filter guard's test case runs")
    add_test(NAME "filter guard: a filter that matches a test case runs it"
        COMMAND dwe_filter_guard_tests "--test-case=${guarded_case}")
    # The guard's own exit code and message, not just any failure: a crash must not pass.
    add_test(NAME "filter guard: a filter that matches no test case fails"
        COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:dwe_filter_guard_tests>
            "-DARGUMENT=--test-case=the filter guard's test" -DEXIT_CODE=2 "-DMESSAGE=matches no test case"
            -P ${PROJECT_SOURCE_DIR}/tooling/cmake/expect_failure.cmake)
    add_test(NAME "filter guard: a catch-all entry may match no test case"
        COMMAND dwe_filter_guard_tests "--test-case=${guarded_case} in another name" --dwe-allow-no-match)
    # The shards of tests/main.cpp: with more shards than cases some are empty, and the case still runs once.
    add_test(NAME "test shards: more shards than cases run each case once"
        COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:dwe_filter_guard_tests>
            "-DARGUMENT=--test-case=${guarded_case}" -DSHARDS=3
            -P ${PROJECT_SOURCE_DIR}/tooling/cmake/check_shards.cmake)
    add_test(NAME "test shards: an empty shard runs no case" COMMAND dwe_filter_guard_tests --dwe-shard=1/2)
    set_tests_properties("test shards: an empty shard runs no case"
        PROPERTIES FAIL_REGULAR_EXPRESSION "test case ran")
    add_test(NAME "test shards: a shard outside its count fails"
        COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:dwe_filter_guard_tests> -DARGUMENT=--dwe-shard=3/2
            -DEXIT_CODE=3 "-DMESSAGE=is not <index>/<count>"
            -P ${PROJECT_SOURCE_DIR}/tooling/cmake/expect_failure.cmake)

    # The decisions of scripts/gate.sh (docs/guides/gate.md), which only runs on a Linux host. -B keeps Python's
    # bytecode out of the sources.
    if(NOT WIN32)
        find_program(DWE_PYTHON3 python3 REQUIRED)
        set(gate_tests_dir ${PROJECT_SOURCE_DIR}/scripts/gate/tests)
        add_test(NAME "gate scripts: the scope of an incremental clang-tidy"
            COMMAND ${DWE_PYTHON3} -B -m unittest -v test_tidy_scope WORKING_DIRECTORY ${gate_tests_dir})
        add_test(NAME "gate scripts: the cache of cooked content"
            COMMAND ${DWE_PYTHON3} -B -m unittest -v test_cook_cache WORKING_DIRECTORY ${gate_tests_dir})
        find_program(DWE_BASH bash REQUIRED)
        add_test(NAME "gate scripts: only build folders of the worktree are deleted"
            COMMAND ${DWE_BASH} ${gate_tests_dir}/test_build_dirs.sh)
        add_test(NAME "gate scripts: a follow-up route runs only after its route, in the same job"
            COMMAND ${DWE_BASH} ${gate_tests_dir}/test_follow_up.sh)
        # The decisions of the release workflows (.github/workflows/release.yml and promote.yml).
        add_test(NAME "release scripts: the versions, the launcher's version and the notes"
            COMMAND ${DWE_PYTHON3} -B -m unittest -v test_release
            WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}/scripts/ci/tests)
        add_test(NAME "release scripts: latest.json names every computer, and installers only of them"
            COMMAND ${DWE_PYTHON3} -B -m unittest -v test_release_manifest
            WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}/scripts/package/tests)
        add_test(NAME "release scripts: the packages' third-party notices cover every licence"
            COMMAND ${DWE_PYTHON3} -B -m unittest -v test_third_party_notices
            WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}/scripts/package/tests)
        # The formatters and linters of scripts/style, and the hooks that run them and check the policy.
        set(style_tests_dir ${PROJECT_SOURCE_DIR}/scripts/style/tests)
        add_test(NAME "style scripts: comments past the column limit are wrapped"
            COMMAND ${DWE_PYTHON3} -B -m unittest -v test_wrap_comments WORKING_DIRECTORY ${style_tests_dir})
        add_test(NAME "style scripts: the pre-commit hook formats staged files, stops on lint errors, passes without Docker"
            COMMAND ${DWE_BASH} ${style_tests_dir}/test_pre_commit.sh)
        add_test(NAME "style scripts: the hooks stop commits that break the publication policy"
            COMMAND ${DWE_BASH} ${style_tests_dir}/test_policy_hooks.sh)
        add_test(NAME "dev scripts: the packages, their dependencies and what a change affects"
            COMMAND ${DWE_PYTHON3} -B -m unittest -v test_packages
            WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}/scripts/tests)
        foreach(check IN ITEMS module_lint clone_check feature_map arch_limits)
            add_test(NAME "architecture checks: ${check}"
                COMMAND ${DWE_PYTHON3} -B -m unittest -v test_${check}
                WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}/scripts/ci/tests)
        endforeach()
    endif()
    # The repository's own tests, outside every package: scripts/dev.sh runs them as the package repo.
    get_property(repo_tests DIRECTORY PROPERTY TESTS)
    set_property(TEST ${repo_tests} APPEND PROPERTY LABELS repo)
endif()

if(DWE_DWX_ONLY)
    add_subdirectory(packages/vendor)
    add_subdirectory(packages/engine/core)
    add_subdirectory(packages/engine/assets)
    add_subdirectory(packages/engine/scene)
    add_subdirectory(packages/game/field)
    add_subdirectory(packages/formats)
    add_subdirectory(apps/dwx)
else()
    add_subdirectory(packages)
    add_subdirectory(apps)
endif()
