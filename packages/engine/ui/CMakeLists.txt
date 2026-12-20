find_package(RmlUi CONFIG REQUIRED)
find_package(Lua REQUIRED)
find_package(sol2 CONFIG REQUIRED)
find_package(lodepng CONFIG REQUIRED)
find_package(Ktx CONFIG REQUIRED)
find_package(Freetype REQUIRED)
find_package(SheenBidi CONFIG REQUIRED)

dwe_add_module(ui
    LAYER services
    SOURCES
        src/addons/UiAddons.cpp
        src/BitmapFont.cpp
        src/code_trust.cpp
        src/document/CommandQueue.cpp
        src/document/DocumentLoader.cpp
        src/document/Documents.cpp
        src/document/DpScale.cpp
        src/document/ElementQueries.cpp
        src/document/HotReload.cpp
        src/document/RmlRuntime.cpp
        src/document/ScriptBridge.cpp
        src/document/SkinSwitch.cpp
        src/document/TextKeys.cpp
        src/document/UiSettings.cpp
        src/fonts/BidiRuns.cpp
        src/fonts/BitmapFaces.cpp
        src/fonts/FallbackChains.cpp
        src/fonts/FontCoverage.cpp
        src/fonts/FontEngine.cpp
        src/fonts/OriginalLookFaces.cpp
        src/fonts/UiFonts.cpp
        src/glyphs/ComposedGlyphs.cpp
        src/glyphs/GlyphCell.cpp
        src/glyphs/GlyphComposer.cpp
        src/glyphs/GlyphShapes.cpp
        src/glyphs/ModernGlyphs.cpp
        src/UiGlyphArt.cpp
        src/ImageReference.cpp
        src/images/ImageFile.cpp
        src/images/ImageReplacement.cpp
        src/input/MenuNavigation.cpp
        src/input/PointerInput.cpp
        src/markers/DotLayer.cpp
        src/markers/MarkerLayer.cpp
        src/markers/MarkerState.cpp
        src/markers/MinimapDecorator.cpp
        src/UiMinimap.cpp
        src/minimap/MinimapMarkerImages.cpp
        src/minimap_disc.cpp
        src/UiNavigation.cpp
        src/original_box.cpp
        src/UiPrompts.cpp
        src/prompts/PromptGlyphs.cpp
        src/prompts/PromptMarkup.cpp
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
        src/UiPlainName.cpp
        src/UiSkin.cpp
        src/SkinCatalog.cpp
        src/skin_styler.cpp
        src/UiSpriteSheetRcss.cpp
        src/text_fit/DrawnRects.cpp
        src/text_fit/ElementGeometry.cpp
        src/text_fit/TextOverflows.cpp
        src/UiTextFont.cpp
        src/UiAddon.cpp
        src/split_layout/split_layout.cpp
        src/touch_scroll/rml_touch_scroll.cpp
        src/Ui.cpp
        src/UiAddonHost.cpp
        src/UiFrame.cpp
        src/UiHudFeed.cpp
        src/UiLook.cpp
        src/UiScreens.cpp
        src/UiValue.cpp
        src/UiCore.cpp
        src/UiContractEntry.cpp
        src/contract/ContractJson.cpp
        src/contract/ContractLuaStubs.cpp
        src/contract/ContractMarkdown.cpp
        src/contract/ContractText.cpp
        src/contract/NativeUiContract.cpp
        src/UiRenderer.cpp
        src/whole_words.cpp
        src/UiWorldMap.cpp
    DEPS core platform input input_gamepad input_touch assets render script
    # FreeType reads which characters each loaded font has (font_engine.cpp: the fallback chains).
    PRIVATE_LIBS RmlUi::RmlUi sol2::sol2 Freetype::Freetype SheenBidi::SheenBidi ${LUA_LIBRARIES}
    # The image tests write indexed PNGs and KTX2 textures; the glyph tests draw the pack's fonts.
    TEST_LIBS lodepng KTX::ktx Freetype::Freetype
    # Every screen in every skin and language takes minutes in a debug build: ctest runs them in parallel,
    # in slices short enough for CI's test parts (packages/tooling/ci/test_timings.json).
    TEST_SHARDS 36)

dwe_add_shaders(dwe_ui FILES shaders/rml.slang)

target_include_directories(dwe_ui SYSTEM PRIVATE ${LUA_INCLUDE_DIR})
target_compile_definitions(dwe_ui PRIVATE SOL_ALL_SAFETIES_ON=1 SOL_NO_EXCEPTIONS=1)
if(TARGET dwe_ui_tests)
    # The tests load the team pack's UI API and fonts and the classic UI's real menus (DWE_UI_PACKS); a test program
    # built here can run on another checkout (packages/testing/support/src/TestSupportUiPacks.hpp).
    target_compile_definitions(dwe_ui_tests PRIVATE DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game")
    target_link_libraries(dwe_ui_tests PRIVATE dwe_test_ui_packs)
    # And the test skin a mod pack adds, which the skin route uses too.
    target_compile_definitions(dwe_ui_tests
        PRIVATE DWE_SKIN_TEST_PACK="${PROJECT_SOURCE_DIR}/packages/testing/mods/ui_skin/test_contrast")
    # The contract test reads which Lua functions the scripts bind and which handlers the UI calls.
    target_compile_definitions(dwe_ui_tests PRIVATE DWE_UI_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/src")
endif()
