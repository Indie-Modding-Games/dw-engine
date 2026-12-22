dwe_add_module(card_duel
    LAYER game
    SOURCES
        src/Cards.cpp
        src/Duel.cpp
        src/GameRules.cpp
        src/Loader.cpp
        src/Seats.cpp
        src/Match.cpp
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
    DEPS core assets ruleset)
