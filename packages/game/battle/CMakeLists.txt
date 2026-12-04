dwe_add_module(battle
    LAYER game
    NESTED_TESTS
    SOURCES
        src/core/aftermath.cpp
        src/core/Battle.cpp
        src/core/battle_systems.cpp
        src/core/checksum.cpp
        src/core/BattleCombatant.cpp
        src/core/BattleJoining.cpp
        src/core/BattleSimulation.cpp
        src/core/BattleState.cpp
        src/core/BattleTextKeys.cpp
        src/rules/BattleBoostedMoves.cpp
        src/rules/CoopScaling.cpp
        src/rules/BattleEnemyDifficulty.cpp
        src/rules/folder_rules_reader.cpp
        src/rules/BattleMoves.cpp
        src/rules/rules_reader.cpp
        src/mechanics/actions/fighter_actions.cpp
        src/mechanics/actions/FighterAttacks.cpp
        src/mechanics/animation/bone_matrix.cpp
        src/mechanics/animation/shown_clips.cpp
        src/mechanics/attacks/attack_hits.cpp
        src/mechanics/attacks/HitLanding.cpp
        src/mechanics/attacks/flattened_shots.cpp
        src/mechanics/attacks/BattleFlights.cpp
        src/mechanics/decisions/enemy_decisions.cpp
        src/mechanics/decisions/fighter_upkeep.cpp
        src/mechanics/decisions/move_plans.cpp
        src/mechanics/decisions/targeting.cpp
        src/mechanics/decisions/targets.cpp
        src/mechanics/decisions/usability.cpp
        src/mechanics/effects/effect_math.cpp
        src/mechanics/effects/EffectRunner.cpp
        src/mechanics/effects/effect_runner_fx.cpp
        src/mechanics/effects/effect_runner_prims.cpp
        src/mechanics/effects/effect_runner_quads.cpp
        src/mechanics/effects/effect_runner_subops.cpp
        src/mechanics/effects/HitParticles.cpp
        src/mechanics/movement/Facings.cpp
        src/mechanics/movement/movement.cpp
        src/mechanics/movement/StepBlocking.cpp
        src/mechanics/status/status_effects.cpp
        src/mechanics/status/StatusVisuals.cpp
        src/mechanics/status/status_visuals_effects.cpp
        src/mechanics/strategies/original_damage.cpp
        src/mechanics/strategies/original_enemy_ai.cpp
        src/mechanics/strategies/original_obedience.cpp
        src/mechanics/strategies/original_partner_ai.cpp
        src/mechanics/strategies/BattleStrategies.cpp
        src/mechanics/player/PlayerRetreat.cpp
        src/mechanics/player/thrown_item.cpp
        src/classic/attack_resolution.cpp
        src/classic/classic_battle.cpp
        src/classic/commanded_decisions.cpp
        src/classic/strip.cpp
        src/folder/defense/defense.cpp
        src/folder/fighters.cpp
        src/folder/folder_battle.cpp
        src/folder/formulas/folder_formulas.cpp
        src/folder/formulas/technique_catalog.cpp
        src/folder/orders/order_book.cpp
        src/folder/orders/order_checks.cpp
        src/folder/orders/order_cycle.cpp
        src/folder/stances/stances.cpp
        src/folder/techniques/techniques.cpp
        src/folder/strip.cpp
    DEPS core assets ruleset)

# The tests read the game pack from the source tree.
if(TARGET dwe_battle_tests)
    target_link_libraries(dwe_battle_tests PRIVATE dwe_test_packs)
    target_compile_definitions(dwe_battle_tests PRIVATE DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game"
                                                        DWE_BATTLE_GOLDEN="${CMAKE_CURRENT_SOURCE_DIR}/tests/golden"
                                                        # Golden files of the user's disc: never in git.
                                                        DWE_LOCAL_GOLDEN="${CMAKE_BINARY_DIR}/golden")
endif()
