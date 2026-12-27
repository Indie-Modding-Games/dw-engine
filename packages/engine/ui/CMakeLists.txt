find_package(Ktx CONFIG REQUIRED)
find_package(lodepng CONFIG REQUIRED)
find_package(Freetype REQUIRED)

# What the game holds of its UI whatever draws it: the Ui facade, the contract, the bitmap fonts and
# glyphs, images, prompts, the minimap and world map data and the draw-list renderer. The screens
# themselves are drawn and run by a backend behind ui::Backend (ui_rmlui).
dwe_add_module(ui
    LAYER services
    SOURCES
        src/BitmapFont.cpp
        src/DpScale.cpp
        src/ImageReference.cpp
        src/Ui.cpp
        src/UiAnswerDesk.cpp
        src/UiBackendChoice.cpp
        src/UiBackendHost.cpp
        src/UiContractCrossing.cpp
        src/UiContractKeys.cpp
        src/UiContractLookup.cpp
        src/UiContractScreens.cpp
        src/UiContractOutbox.cpp
        src/UiContractStore.cpp
        src/UiContractTypes.cpp
        src/UiHostServices.cpp
        src/UiHostViews.cpp
        src/UiInputFeed.cpp
        src/UiRendererGfx.cpp
        src/UiTouchFling.cpp
        src/UiAddon.cpp
        src/UiAddonHost.cpp
        src/UiContractEntry.cpp
        src/UiFrame.cpp
        src/UiGlyphArt.cpp
        src/UiHudFeed.cpp
        src/UiInspection.cpp
        src/UiLook.cpp
        src/UiMinimap.cpp
        src/UiMinimapGround.cpp
        src/UiNavigation.cpp
        src/UiPlainName.cpp
        src/UiPrompts.cpp
        src/UiRenderer.cpp
        src/UiScreens.cpp
        src/UiTableBackend.cpp
        src/UiTextFont.cpp
        src/UiValue.cpp
        src/UiWorldMap.cpp
        src/contract/ContractJson.cpp
        src/contract/ContractText.cpp
        src/glyphs/ComposedGlyphs.cpp
        src/glyphs/GlyphCell.cpp
        src/glyphs/GlyphComposer.cpp
        src/glyphs/GlyphShapes.cpp
        src/glyphs/ModernGlyphs.cpp
        src/host/HostBindingsContract.cpp
        src/host/HostBindingsFiles.cpp
        src/host/HostBindingsGfx.cpp
        src/host/HostBindingsRuntime.cpp
        src/images/ImageFile.cpp
        src/images/ImageReplacement.cpp
        src/minimap/MinimapGroundPaint.cpp
        src/minimap/MinimapMarkerImages.cpp
        src/prompts/PromptGlyphs.cpp
        src/prompts/PromptMarkup.cpp
        src/table/DocumentsCalls.cpp
        src/table/TableFrame.cpp
        src/table/TableInput.cpp
        src/table/TableInspection.cpp
        src/table/TableLook.cpp
        src/table/TableScreens.cpp
    DEPS core platform input input_gamepad input_touch assets localization render
    # The host tables and the backend table are the C ABI of packages/ui_backend (dwe_ui_backend.h).
    PUBLIC_LIBS dwe::ui_backend_abi
    # The image tests write indexed PNGs and KTX2 textures; the glyph tests draw the pack's fonts.
    TEST_LIBS lodepng KTX::ktx Freetype::Freetype)

dwe_add_shaders(dwe_ui FILES shaders/rml.slang)
# A UI pack's backend library is opened with dlopen (UiBackendChoice.cpp).
target_link_libraries(dwe_ui PRIVATE ${CMAKE_DL_LIBS})

if(TARGET dwe_ui_tests)
    # The tests load the team pack's UI API and fonts and the classic UI's real menus (DWE_UI_PACKS); a test program
    # built here can run on another checkout (packages/testing/support/src/TestSupportUiPacks.hpp).
    target_compile_definitions(dwe_ui_tests PRIVATE DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game")
    target_link_libraries(dwe_ui_tests PRIVATE dwe_test_ui_packs)
    # And the test skin a mod pack adds, which the skin route uses too.
    target_compile_definitions(dwe_ui_tests
        PRIVATE DWE_SKIN_TEST_PACK="${PROJECT_SOURCE_DIR}/packages/testing/mods/ui_skin/test_contrast")
    target_compile_definitions(dwe_ui_tests PRIVATE DWE_UI_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/src")
endif()
