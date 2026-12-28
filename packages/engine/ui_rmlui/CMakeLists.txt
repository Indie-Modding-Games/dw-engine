find_package(RmlUi CONFIG REQUIRED)
find_package(Lua REQUIRED)
find_package(sol2 CONFIG REQUIRED)
find_package(lodepng CONFIG REQUIRED)
find_package(Ktx CONFIG REQUIRED)
find_package(Freetype REQUIRED)
find_package(SheenBidi CONFIG REQUIRED)

# The RmlUi + Lua backend of the Ui (docs/architecture/modules.md#ui-backend): documents, skins,
# fonts, scripts and addons, behind the ui::Backend calls.
dwe_add_module(ui_rmlui
    LAYER services
    SOURCES
        src/RmlUiAddonHost.cpp
        src/RmlUiBackend.cpp
        src/RmlUiFrame.cpp
        src/RmlUiHudFeed.cpp
        src/RmlUiLook.cpp
        src/RmlUiScreens.cpp
        src/SkinCatalog.cpp
        src/UiCore.cpp
        src/UiSkin.cpp
        src/UiSpriteSheetRcss.cpp
        src/addons/UiAddons.cpp
        src/code_trust.cpp
        src/contract/ContractLuaStubs.cpp
        src/contract/NativeUiContract.cpp
        src/document/CommandQueue.cpp
        src/document/DocumentLoader.cpp
        src/document/Documents.cpp
        src/document/ElementQueries.cpp
        src/document/HotReload.cpp
        src/document/RmlRuntime.cpp
        src/document/ScriptBridge.cpp
        src/document/SkinSwitch.cpp
        src/document/TextKeys.cpp
        src/document/UiSettings.cpp
        src/safe_area/SafeAreaLayout.cpp
        src/fonts/BidiRuns.cpp
        src/fonts/BitmapFaces.cpp
        src/fonts/FallbackChains.cpp
        src/fonts/FontCoverage.cpp
        src/fonts/FontEngine.cpp
        src/fonts/OriginalLookFaces.cpp
        src/fonts/UiFonts.cpp
        src/input/MenuNavigation.cpp
        src/input/PointerInput.cpp
        src/markers/DotLayer.cpp
        src/markers/MarkerLayer.cpp
        src/markers/MarkerState.cpp
        src/markers/MinimapDecorator.cpp
        src/markers/MinimapPaintings.cpp
        src/DiscBands.cpp
        src/DiscMesh.cpp
        src/minimap_disc.cpp
        src/original_box.cpp
        src/rendering/DrawRecorder.cpp
        src/rendering/ImageSmoother.cpp
        src/rendering/RenderBridge.cpp
        src/rendering/TextureStore.cpp
        src/rml_interfaces.cpp
        src/scripting/AddonSandbox.cpp
        src/scripting/DocumentApi.cpp
        src/scripting/ElementApi.cpp
        src/scripting/EventApi.cpp
        src/scripting/HooksApi.cpp
        src/scripting/LuaCallFrame.cpp
        src/scripting/LuaChecks.cpp
        src/scripting/LuaPush.cpp
        src/scripting/MessageApi.cpp
        src/scripting/ScriptInstancers.cpp
        src/scripting/ScriptRunner.cpp
        src/scripting/ScriptedDocument.cpp
        src/scripting/Scripting.cpp
        src/scripting/SettingsApi.cpp
        src/scripting/TextApi.cpp
        src/scripting/UiApiScripts.cpp
        src/scripting/UiLuaApi.cpp
        src/skin_styler.cpp
        src/split_layout/split_layout.cpp
        src/table/MinimapCalls.cpp
        src/table/RmlUiTable.cpp
        src/table/RmlUiTableCore.cpp
        src/table/RmlUiTableDocuments.cpp
        src/table/RmlUiTableInspect.cpp
        src/text_fit/DrawnRects.cpp
        src/text_fit/ElementGeometry.cpp
        src/text_fit/TextOverflows.cpp
        src/touch_scroll/rml_touch_scroll.cpp
        src/whole_words.cpp
    DEPS ui script
    # FreeType reads which characters each loaded font has (FontEngine.cpp: the fallback chains).
    PRIVATE_LIBS RmlUi::RmlUi sol2::sol2 Freetype::Freetype SheenBidi::SheenBidi ${LUA_LIBRARIES}
    # The image tests write indexed PNGs and KTX2 textures; the glyph tests draw the pack's fonts.
    TEST_LIBS lodepng KTX::ktx Freetype::Freetype
    # Every screen in every skin and language takes minutes in a debug build: ctest runs them in parallel,
    # in slices short enough for CI's test parts (packages/tooling/ci/test_timings.json).
    TEST_SHARDS 36)

target_include_directories(dwe_ui_rmlui SYSTEM PRIVATE ${LUA_INCLUDE_DIR})
target_compile_definitions(dwe_ui_rmlui PRIVATE SOL_ALL_SAFETIES_ON=1 SOL_NO_EXCEPTIONS=1)
if(TARGET dwe_ui_rmlui_tests)
    # The tests load the team pack's UI API and fonts and the classic UI's real menus (DWE_UI_PACKS); a test program
    # built here can run on another checkout (packages/testing/support/src/TestSupportUiPacks.hpp).
    target_compile_definitions(dwe_ui_rmlui_tests
        PRIVATE DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game")
    target_link_libraries(dwe_ui_rmlui_tests PRIVATE dwe_test_ui_packs)
    # And the test skin a mod pack adds, which the skin route uses too.
    target_compile_definitions(dwe_ui_rmlui_tests
        PRIVATE DWE_SKIN_TEST_PACK="${PROJECT_SOURCE_DIR}/packages/testing/mods/ui_skin/test_contrast")
    # The contract test reads which Lua functions the scripts bind and which handlers the UI calls.
    target_compile_definitions(dwe_ui_rmlui_tests PRIVATE DWE_UI_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/src")
    # The source-tree and language helpers the ui tests share.
    target_include_directories(dwe_ui_rmlui_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../ui/tests "${PROJECT_SOURCE_DIR}")
endif()
