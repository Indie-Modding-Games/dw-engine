cmake_minimum_required(VERSION 3.30)

project(dwe VERSION 0.9.0 LANGUAGES C CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# The project uses headers, not C++ modules (ADR 0008): without the scan, no source is preprocessed twice, and the
# compile commands that clang-tidy reads exist right after configuring, before any build.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

include(CTest)
include(packages/tooling/cmake/DweModule.cmake)
# Only dwx and the libraries it reads with, for a device that runs the disc reader but not the game: the Android
# launcher (docs/architecture/android.md).
option(DWE_DWX_ONLY "Build only dwx and the modules it needs" OFF)
if(NOT DWE_DWX_ONLY)
    include(packages/tooling/cmake/DweShaders.cmake)
endif()

# The folder of the UI's packs: the classic UI (dw-ui-classic), pinned as a submodule. A development build mounts it
# next to the team's packs and a package installs it with them (docs/architecture/ui.md, "Where the UI lives").
set(DWE_UI_PACKS "${PROJECT_SOURCE_DIR}/packages/ui_classic/packs" CACHE PATH "The folder of the UI's packs")
if(NOT EXISTS "${DWE_UI_PACKS}/ui_classic/pack.yaml")
    message(WARNING "No classic UI in ${DWE_UI_PACKS}: the game shows no menus "
        "(git submodule update --init packages/ui_classic)")
endif()

# The disc extractor (dwx and the formats it reads): the dw-extractor repository, pinned as a submodule, whose own tests
# run there (DWE_EXTRACTOR_TESTS).
set(DWE_EXTRACTOR_DIR "${PROJECT_SOURCE_DIR}/packages/extractor" CACHE PATH "The folder of the disc extractor")
if(NOT EXISTS "${DWE_EXTRACTOR_DIR}/dwx/CMakeLists.txt")
    message(FATAL_ERROR "No extractor in ${DWE_EXTRACTOR_DIR} (git submodule update --init packages/extractor)")
endif()

# The UI backends the game links, the first one its built-in default, and whether it opens the backend library a UI
# pack's addon.yaml names (`backend: <file>`); without, only linked backends run (docs/architecture/modules.md,
# "Linked backends and libraries").
set(DWE_UI_BACKENDS "rmlui" CACHE STRING "The UI backends the game links, its default first (rmlui, recording)")
# Backends of other repositories: name=folder, each with a CMakeLists.txt that makes the target ui_backend_<name>.
set(DWE_UI_BACKEND_DIRS "$ENV{DWE_UI_BACKEND_DIRS}" CACHE STRING "Folders of UI backends to link (name=folder;...)")
option(DWE_UI_PLUGINS "Open the backend library a UI pack names" OFF)

if(BUILD_TESTING)
    find_package(doctest CONFIG REQUIRED)
    add_library(dwe_test_main STATIC packages/testing/main.cpp packages/testing/support/src/TestSupportUserAssets.cpp
        packages/testing/support/src/TestSkip.cpp)
    target_link_libraries(dwe_test_main PUBLIC doctest::doctest)
    # What the tests of every module share (docs/modules/tests/support.md).
    target_include_directories(dwe_test_main PUBLIC ${PROJECT_SOURCE_DIR}/packages/testing/support/src)
    # doctest prints failed comparisons through std::ostream, which libc++ brings in with <string> but the MSVC STL
    # does not: USE_STD_HEADERS makes doctest include <ostream> itself.
    target_compile_definitions(dwe_test_main PUBLIC
        DOCTEST_CONFIG_NO_EXCEPTIONS_BUT_WITH_ALL_ASSERTS DOCTEST_CONFIG_USE_STD_HEADERS)
    dwe_apply_options(dwe_test_main)
    dwe_unity_doctest(dwe_test_main)
    # The signaling server's recorded transcripts and their replay (packages/testing/support/src/SignalReplay.hpp),
    # for the tests that hold the game's client to what the server says.
    find_package(nlohmann_json CONFIG REQUIRED)
    add_library(dwe_signal_replay INTERFACE)
    target_link_libraries(dwe_signal_replay INTERFACE dwe_test_main nlohmann_json::nlohmann_json)
    target_compile_definitions(dwe_signal_replay INTERFACE
        DWE_SIGNAL_TRANSCRIPTS="${PROJECT_SOURCE_DIR}/packages/testing/support/signal")
    # Packs mounted for the tests: a pack over a stand-in base, or the user's extracted content
    # (packages/testing/support/src/StandInBasePacks.hpp, ExtractedContentPacks.hpp).
    add_library(dwe_test_packs INTERFACE)
    target_link_libraries(dwe_test_packs INTERFACE dwe_test_main dwe::assets)
    # The UI's packs and the minimal UI pack, for the tests that show screens (TestSupportUiPacks.hpp).
    add_library(dwe_test_ui_packs INTERFACE)
    target_link_libraries(dwe_test_ui_packs INTERFACE dwe_test_main)
    target_compile_definitions(dwe_test_ui_packs INTERFACE DWE_UI_PACKS="${DWE_UI_PACKS}"
        DWE_UI_TEST_PACK="${PROJECT_SOURCE_DIR}/packages/testing/ui_test_pack")

    # The guard of packages/testing/main.cpp: an entry whose --test-case filter matches nothing fails, here a truncated name.
    add_executable(dwe_filter_guard_tests packages/testing/filter_guard_tests.cpp)
    target_link_libraries(dwe_filter_guard_tests PRIVATE dwe_test_main)
    dwe_apply_options(dwe_filter_guard_tests)
    dwe_use_utf8(dwe_filter_guard_tests)
    # The repository's own tests, outside every package (packages/tooling/dev.sh --filter repo).
    _dwe_package_targets(repo)
    add_dependencies(pkg_repo_tests dwe_filter_guard_tests)
    set(guarded_case "the filter guard's test case runs")
    add_test(NAME "filter guard: a filter that matches a test case runs it"
        COMMAND dwe_filter_guard_tests "--test-case=${guarded_case}")
    # The guard's own exit code and message, not just any failure: a crash must not pass.
    add_test(NAME "filter guard: a filter that matches no test case fails"
        COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:dwe_filter_guard_tests>
            "-DARGUMENT=--test-case=the filter guard's test" -DEXIT_CODE=2 "-DMESSAGE=matches no test case"
            -P ${PROJECT_SOURCE_DIR}/packages/tooling/cmake/expect_failure.cmake)
    add_test(NAME "filter guard: a catch-all entry may match no test case"
        COMMAND dwe_filter_guard_tests "--test-case=${guarded_case} in another name" --dwe-allow-no-match)
    # The shards of packages/testing/main.cpp: with more shards than cases some are empty, and the case still runs once.
    add_test(NAME "test shards: more shards than cases run each case once"
        COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:dwe_filter_guard_tests>
            "-DARGUMENT=--test-case=${guarded_case}" -DSHARDS=3
            -P ${PROJECT_SOURCE_DIR}/packages/tooling/cmake/check_shards.cmake)
    add_test(NAME "test shards: an empty shard runs no case" COMMAND dwe_filter_guard_tests --dwe-shard=1/2)
    set_tests_properties("test shards: an empty shard runs no case"
        PROPERTIES FAIL_REGULAR_EXPRESSION "test case ran")
    add_test(NAME "test shards: a shard outside its count fails"
        COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:dwe_filter_guard_tests> -DARGUMENT=--dwe-shard=3/2
            -DEXIT_CODE=3 "-DMESSAGE=is not <index>/<count>"
            -P ${PROJECT_SOURCE_DIR}/packages/tooling/cmake/expect_failure.cmake)

    # The decisions of packages/tooling/gate.sh (docs/guides/gate.md), which only runs on a Linux host. -B keeps Python's
    # bytecode out of the sources.
    if(NOT WIN32)
        find_program(DWE_PYTHON3 python3 REQUIRED)
        set(gate_tests_dir ${PROJECT_SOURCE_DIR}/packages/tooling/gate/tests)
        add_test(NAME "gate scripts: the scope of an incremental clang-tidy"
            COMMAND ${DWE_PYTHON3} -B -m unittest -v test_tidy_scope WORKING_DIRECTORY ${gate_tests_dir})
        add_test(NAME "gate scripts: the cache of cooked content"
            COMMAND ${DWE_PYTHON3} -B -m unittest -v test_cook_cache WORKING_DIRECTORY ${gate_tests_dir})
        find_program(DWE_BASH bash REQUIRED)
        add_test(NAME "gate scripts: only build folders of the worktree are deleted"
            COMMAND ${DWE_BASH} ${gate_tests_dir}/test_build_dirs.sh)
        add_test(NAME "gate scripts: a follow-up route runs only after its route, in the same job"
            COMMAND ${DWE_BASH} ${gate_tests_dir}/test_follow_up.sh)
        # The decisions of the release workflows (.github/workflows/release.yml).
        add_test(NAME "release scripts: the versions and the notes"
            COMMAND ${DWE_PYTHON3} -B -m unittest -v test_release
            WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}/packages/tooling/ci/tests)
        add_test(NAME "release scripts: the CI's test parts and its minutes report"
            COMMAND ${DWE_PYTHON3} -B -m unittest -v test_test_shards test_ci_minutes
            WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}/packages/tooling/ci/tests)
        add_test(NAME "release scripts: computers join a published release, manifests last"
            COMMAND ${DWE_PYTHON3} -B -m unittest -v test_release_join test_release_files test_publish_checks
                test_rerun_unstarted
            WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}/packages/tooling/ci/tests)
        add_test(NAME "release scripts: the Actions caches stay within the budget, the checks' first"
            COMMAND ${DWE_PYTHON3} -B -m unittest -v test_cache_budget
            WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}/packages/tooling/ci/tests)
        add_test(NAME "release scripts: latest.json names every computer, and installers only of them"
            COMMAND ${DWE_PYTHON3} -B -m unittest -v test_release_manifest
            WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}/packages/tooling/package/tests)
        add_test(NAME "release scripts: the packages' third-party notices cover every licence"
            COMMAND ${DWE_PYTHON3} -B -m unittest -v test_third_party_notices
            WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}/packages/tooling/package/tests)
        # The formatters and linters of packages/tooling/style, and the hooks that run them and check the policy.
        set(style_tests_dir ${PROJECT_SOURCE_DIR}/packages/tooling/style/tests)
        add_test(NAME "style scripts: comments past the column limit are wrapped"
            COMMAND ${DWE_PYTHON3} -B -m unittest -v test_wrap_comments WORKING_DIRECTORY ${style_tests_dir})
        add_test(NAME "style scripts: the pre-commit hook formats staged files, stops on lint errors, passes without Docker"
            COMMAND ${DWE_BASH} ${style_tests_dir}/test_pre_commit.sh)
        add_test(NAME "style scripts: the hooks stop commits that break the publication policy"
            COMMAND ${DWE_BASH} ${style_tests_dir}/test_policy_hooks.sh)
        add_test(NAME "dev scripts: the packages, their dependencies and what a change affects"
            COMMAND ${DWE_PYTHON3} -B -m unittest -v test_packages
            WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}/packages/tooling/tests)
        add_test(NAME "dev scripts: the oracle finds where made-up traces diverge"
            COMMAND ${DWE_PYTHON3} -B -m unittest -v test_oracle_compare
            WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}/packages/tooling/tests)
        # The saved captures of the original stay out of git: skipped without DWE_ORACLE_TRACES (the local gate sets it).
        add_test(NAME "dev scripts: the oracle on the saved captures diverges where it did"
            COMMAND ${DWE_PYTHON3} -B test_oracle_saved_traces.py
            WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}/packages/tooling/tests)
        set_tests_properties("dev scripts: the oracle on the saved captures diverges where it did"
            PROPERTIES SKIP_RETURN_CODE ${DWE_SKIPPED_TEST_EXIT_CODE} LABELS slow)
        foreach(check IN ITEMS module_lint clone_check contract_names feature_map arch_limits layout_rules
                shader_pointers)
            add_test(NAME "architecture checks: ${check}"
                COMMAND ${DWE_PYTHON3} -B -m unittest -v test_${check}
                WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}/packages/tooling/ci/tests)
        endforeach()
    endif()
    # The repository's own tests, outside every package: packages/tooling/dev.sh runs them as the package repo.
    get_property(repo_tests DIRECTORY PROPERTY TESTS)
    set_property(TEST ${repo_tests} APPEND PROPERTY LABELS repo)
endif()

if(DWE_DWX_ONLY)
    add_subdirectory(vendors)
    add_subdirectory(packages/engine/platform/process_log)
    add_subdirectory(packages/engine/core)
    add_subdirectory(packages/engine/assets)
    add_subdirectory(packages/engine/assets/species)
    add_subdirectory(packages/engine/ruleset)
    add_subdirectory(packages/engine/scene)
    add_subdirectory(packages/game/field)
    add_subdirectory(${DWE_EXTRACTOR_DIR}/formats ${PROJECT_BINARY_DIR}/packages/formats)
    add_subdirectory(packages/engine/video)
    if(EXISTS "${DWE_EXTRACTOR_DIR}/polish/CMakeLists.txt")
        add_subdirectory(${DWE_EXTRACTOR_DIR}/polish ${PROJECT_BINARY_DIR}/packages/polish)
    endif()
    add_subdirectory(${DWE_EXTRACTOR_DIR}/dwx ${PROJECT_BINARY_DIR}/apps/dwx)
else()
    # Build wrappers for external libraries first: the engine and formats link them.
    add_subdirectory(vendors)
    add_subdirectory(packages)
    add_subdirectory(apps)
    # The performance budget measures the apps, so it comes after them.
    add_subdirectory(packages/testing/perf)
endif()
