dwe_add_module(card_duel
    LAYER game
    SOURCES
        src/Cards.cpp
        src/Duel.cpp
        src/GameRules.cpp
        src/Lesson.cpp
        src/Loader.cpp
        src/Seats.cpp
        src/Match.cpp
        src/Music.cpp
        src/Sounds.cpp
        src/deck/AutoDeck.cpp
        src/deck/CardTraits.cpp
        src/deck/DeckPairs.cpp
        src/deck/DeckRulebook.cpp
        src/deck/DeckRules.cpp
        src/deck/DeckShelf.cpp
        src/ai/AttackChoice.cpp
        src/ai/DuelAi.cpp
        src/ai/EvolvePlan.cpp
        src/ai/Forecast.cpp
        src/ai/Place.cpp
        src/ai/Points.cpp
        src/ai/Queries.cpp
        src/ai/Redraw.cpp
        src/ai/SupportChoice.cpp
        src/rules/Apply.cpp
        src/rules/Battle.cpp
        src/rules/EffectActions.cpp
        src/rules/EffectVm.cpp
        src/rules/Evolve.cpp
        src/rules/Moves.cpp
        src/rules/Turn.cpp
        src/rules/TurnBattle.cpp
        src/rules/Zones.cpp
        src/figures/Acts.cpp
        src/figures/Director.cpp
        src/figures/Figures.cpp
        src/figures/NoteReader.cpp
        src/words/ActionPhrases.cpp
        src/words/ConditionPhrases.cpp
        src/words/EffectShapes.cpp
        src/words/EffectWords.cpp
        src/words/EvolveWords.cpp
    DEPS core assets ruleset animation)

# The deck and figure tests read the game pack from the source tree.
if(TARGET dwe_card_duel_tests)
    target_compile_definitions(dwe_card_duel_tests PRIVATE
        DWE_ORIGINAL_RULES="${PROJECT_SOURCE_DIR}/packages/content/packs/game/rules/original"
        DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game")
endif()
