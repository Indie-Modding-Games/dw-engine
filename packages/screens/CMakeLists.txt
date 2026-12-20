# The view models of the game's screens (battle, the field HUD, the partner's status, the item bag): plain values
# built from the session and the battle, published to the UI as the settings its documents read. No rule is decided
# here.
dwe_add_module(screens
    LAYER presentation
    SOURCES
        src/BagView.cpp
        src/PlayerToolsView.cpp
        src/ScreensCommandMenu.cpp
        src/CommandShout.cpp
        src/BattleIntro.cpp
        src/BattleIntroBanner.cpp
        src/intro/BannerGeometry.cpp
        src/BattleView.cpp
        src/BattleViewSettings.cpp
        src/BattleViewWords.cpp
        src/BattleEndView.cpp
        src/DamageNumbers.cpp
        src/ScreensDeathCountdown.cpp
        src/ScreensEnemyHpBars.cpp
        src/FieldHudView.cpp
        src/CareMenuView.cpp
        src/ScreensFinisherGauge.cpp
        src/LivesBox.cpp
        src/NameKeys.cpp
        src/ScreensPartnerBars.cpp
        src/PartnerStatusView.cpp
        src/PartnerTraitsView.cpp
        src/PlayerPerksView.cpp
        src/TechniquePages.cpp
        src/ScreenSettings.cpp
        src/ScreensStunSigns.cpp
    DEPS core assets species localization ruleset ui battle inventory partner session)

if(TARGET dwe_screens_tests)
    # The made-up moves of the battle tests (packages/game/battle/tests/fixture.hpp) and the game pack they read the
    # rules from.
    target_include_directories(dwe_screens_tests PRIVATE "${PROJECT_SOURCE_DIR}")
    target_compile_definitions(dwe_screens_tests PRIVATE DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game")
endif()
