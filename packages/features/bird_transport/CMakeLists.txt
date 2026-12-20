find_package(lodepng CONFIG REQUIRED)

# The bird transport the story opens: its service walks the talk over session::BirdTransport, its presenter shows the
# bird_transport document and its controller routes the document's commands.
dwe_add_module(bird_transport_feature
    LAYER features
    SOURCES
        src/BirdTransportFeature.cpp
        src/screen/BirdTransportController.cpp
        src/screen/BirdTransportPresenter.cpp
        src/talk/BirdTransportService.cpp
    DEPS core assets input localization ui modules routing ui_contract screens session story
    NESTED_TESTS
    # The tests draw the game pack's real document (packages/engine/ui_rmlui/tests/game_pack_fixture.hpp).
    TEST_LIBS lodepng)

if(TARGET dwe_bird_transport_feature_tests)
    # The game pack fixture makes its Ui with the RmlUi backend.
    target_link_libraries(dwe_bird_transport_feature_tests PRIVATE dwe_ui_rmlui)
    target_compile_definitions(dwe_bird_transport_feature_tests
        PRIVATE DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game")
    target_link_libraries(dwe_bird_transport_feature_tests PRIVATE dwe_test_ui_packs)
    # The session's test packs and the classic UI's screen, with the made-up tables they include as
    # "packages/game/<system>/tests/fixture.hpp".
    target_include_directories(dwe_bird_transport_feature_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests"
        "${PROJECT_SOURCE_DIR}"
        "${PROJECT_SOURCE_DIR}/packages/session/tests" "${PROJECT_SOURCE_DIR}/packages/engine/ui_rmlui/tests"
        "${PROJECT_SOURCE_DIR}/packages/engine/ui/tests")
endif()
