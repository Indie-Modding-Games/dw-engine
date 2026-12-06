dwe_add_module(tournament
    LAYER game
    SOURCES
        src/arena.cpp
        src/bracket.cpp
        src/BracketAnimation.cpp
        src/BracketLayout.cpp
        src/bracket/BracketBoard.cpp
        src/bracket/BracketSteps.cpp
        src/ChampionShow.cpp
        src/champion/ChampionCamera.cpp
        src/champion/ChampionFade.cpp
        src/champion/ChampionLetters.cpp
        src/cup_data.cpp
        src/TournamentCupExtras.cpp
        src/rules.cpp
        src/schedule.cpp
        src/show/EndCamera.cpp
        src/show/IntroCaption.cpp
        src/show/IntroCast.cpp
        src/show/IntroChase.cpp
        src/show/MatchCamera.cpp
        src/show/MatchIntro.cpp
        src/show/MatchLetters.cpp
        src/show/ShowMath.cpp
        src/show/SpinCurves.cpp
        src/show/TimeUpNotice.cpp
        src/show/VersusScoreShow.cpp
        src/show/VersusWinLetters.cpp
    DEPS core assets ruleset)

# The tests read the game pack from the source tree.
if(TARGET dwe_tournament_tests)
    target_compile_definitions(dwe_tournament_tests PRIVATE DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game")
endif()
