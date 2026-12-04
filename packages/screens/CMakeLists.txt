# The view models of the game's screens (battle, the field HUD, the partner's status, the item bag): plain values
# built from the session and the battle, published to the UI as the settings its documents read. No rule is decided
# here.
dwe_add_module(screens
    LAYER presentation
    SOURCES
        src/bag_view.cpp
        src/command_menu.cpp
        src/command_shout.cpp
        src/battle_intro.cpp
        src/battle_view.cpp
        src/damage_numbers.cpp
        src/death_countdown.cpp
        src/enemy_hp_bars.cpp
        src/field_hud_view.cpp
        src/finisher_gauge.cpp
        src/lives_box.cpp
        src/name_keys.cpp
        src/partner_bars.cpp
        src/partner_status_view.cpp
        src/screen_settings.cpp
        src/stun_signs.cpp
    DEPS core assets species localization ruleset ui battle inventory partner session)

if(TARGET dwe_screens_tests)
    # The made-up moves of the battle tests (packages/game/battle/tests/fixture.hpp) and the game pack they read the
    # rules from.
    target_include_directories(dwe_screens_tests PRIVATE "${PROJECT_SOURCE_DIR}")
    target_compile_definitions(dwe_screens_tests PRIVATE DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game")
endif()
