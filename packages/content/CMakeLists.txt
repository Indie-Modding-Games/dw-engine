find_package(lodepng CONFIG REQUIRED)

# How the apps mount the packs: the content folder, its packs/ folder, the team's packs and the mods, as one virtual
# file system. The game and dwe-sim mount them the same way.
dwe_add_module(content
    LAYER apps
    SOURCES
        src/ContentDevAssets.cpp
        src/ContentDevDisc.cpp
        src/disc_image/ContentCueSheet.cpp
        src/disc_image/ContentPickedImage.cpp
        src/DiscInstall.cpp
        src/folder.cpp
        src/install/DwxRun.cpp
        src/install/InstallPipeline.cpp
        src/install/PackInstall.cpp
        src/GameContent.cpp
        src/team_packs/ContentTeamPacks.cpp
        src/text.cpp
        src/ContentUserUiAddons.cpp
        src/ZipArchive.cpp
    DEPS core assets platform species
    # The player's UI addons may come as .zip archives: lodepng inflates their files.
    PRIVATE_LIBS lodepng
    # Its tests check the game pack and the example mod with dwx validate.
    TEST_LIBS lodepng dwe::dwx dwe::formats)

# The team's packs (game rules, menus, HUD, fonts) are read from the source tree when the content folder has no game
# pack of its own and no package's packs/ folder is next to the executable's, so editing them reloads them live.
# A package build (DWE_PACKAGE) names no folder of the build machine: its packs are next to the executable.
# It ships them as .pak archives and loads only those (content::teamPacksFolder).
if(NOT DWE_PACKAGE)
    target_compile_definitions(dwe_content PRIVATE DWE_TEAM_PACKS="${PROJECT_SOURCE_DIR}/packages/content/packs"
        DWE_UI_PACKS="${DWE_UI_PACKS}")
else()
    target_compile_definitions(dwe_content PRIVATE DWE_PACKAGE)
endif()

if(BUILD_TESTING)
    # The banner's document in the classic UI and its texts in the game pack name the banner key that content owns.
    target_compile_definitions(dwe_content_tests PRIVATE DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game"
        DWE_SCHEMA_DIR="${PROJECT_SOURCE_DIR}/packages/content/schemas"
        DWE_EXAMPLE_MOD="${PROJECT_SOURCE_DIR}/packages/testing/mods/example_mod")
    target_include_directories(dwe_content_tests PRIVATE "${DWE_EXTRACTOR_DIR}/formats/tests")
    target_link_libraries(dwe_content_tests PRIVATE dwe_test_ui_packs)
    if(DWE_PACKAGE)
        target_compile_definitions(dwe_content_tests PRIVATE DWE_PACKAGE)
    endif()
endif()
