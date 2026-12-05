# The game session: the session-layer glue of the game systems (ruleset, clock, field, partner, save, and the systems that
# plug in as adapters), which the game and dwe-sim play the same way. Game modules never use each other (rule 4 of
# apps/docs/architecture/dependency-rules.md), so this is the one place that joins them.
dwe_add_module(session
    LAYER session
    SOURCES
        src/BattleAdapter.cpp
        src/BattleAdapterThrows.cpp
        src/BattleFighters.cpp
        src/BattleMoveBook.cpp
        src/BattleMoveNumbers.cpp
        src/BattlePartnerForms.cpp
        src/BattleTables.cpp
        src/BattleRegistry.cpp
        src/CalendarAdapter.cpp
        src/CityAdapter.cpp
        src/MedalsAdapter.cpp
        src/EvolutionActions.cpp
        src/EvolutionAdapter.cpp
        src/EvolutionCatalog.cpp
        src/EvolutionHold.cpp
        src/EvolutionRecord.cpp
        src/EvolutionSources.cpp
        src/SessionFieldFacts.cpp
        src/FieldItemsAdapter.cpp
        src/FishingAdapter.cpp
        src/GameHooks.cpp
        src/TournamentAdapter.cpp
        src/TournamentArenas.cpp
        src/TournamentLines.cpp
        src/TournamentLookups.cpp
        src/TournamentRegistration.cpp
        src/TournamentRun.cpp
        src/TournamentTables.cpp
        src/SessionVersusMatch.cpp
        src/SessionVersusSeries.cpp
        src/CurlingAdapter.cpp
        src/ShopJobAdapter.cpp
        src/MapHeadLineKeys.cpp
        src/PoopAdapter.cpp
        src/PoopCareAdapter.cpp
        src/CardsAdapter.cpp
        src/SessionGameClear.cpp
        src/GameSession.cpp
        src/SessionActivities.cpp
        src/SessionAudio.cpp
        src/SessionAutosave.cpp
        src/SessionCare.cpp
        src/SessionField.cpp
        src/SessionGuestClock.cpp
        src/SessionHostClock.cpp
        src/SessionParts.cpp
        src/SessionPartnerLead.cpp
        src/SessionProgress.cpp
        src/SessionRuleBook.cpp
        src/SessionSaves.cpp
        src/SessionWorldClock.cpp
        src/GameSystems.cpp
        src/GymAdapter.cpp
        src/GymFieldActors.cpp
        src/GymFieldPorts.cpp
        src/InventoryAdapter.cpp
        src/ItemsSetAside.cpp
        src/ItemUseRules.cpp
        src/SessionMapHeadLines.cpp
        src/MapVisits.cpp
        src/WeatherSeed.cpp
        src/PartnerMoves.cpp
        src/PartnerView.cpp
        src/SessionSaveSections.cpp
        src/SessionRules.cpp
        src/MusicPlayer.cpp
        src/SessionMusic.cpp
        src/SessionSound.cpp
        src/SoundEffects.cpp
        src/SpeciesSoundBanks.cpp
        src/SpeciesSoundSlots.cpp
        src/StageSoundBank.cpp
        src/SessionSharedClock.cpp
        src/BattleEffects.cpp
        src/SessionEffectFixes.cpp
        src/DiscardMenu.cpp
        src/ItemTrader.cpp
        src/BirdTransport.cpp
        src/ItemKeeper.cpp
        src/SessionJukebox.cpp
        src/CardShop.cpp
        src/MeritShop.cpp
        src/ModScripts.cpp
        src/ShopCounter.cpp
        src/SessionSlotNames.cpp
        src/StoryAdapter.cpp
        src/StoryAdapterPorts.cpp
        src/StoryCoopShares.cpp
        src/StoryFieldLink.cpp
        src/StoryNewGame.cpp
        src/StoryNpcContacts.cpp
        src/StoryPlayerRecord.cpp
        src/StorySaveSection.cpp
        src/StoryScripts.cpp
        src/StorySectionRules.cpp
        src/SessionStoryLua.cpp
        src/StoryModules.cpp
        src/StoryPatches.cpp
        src/SessionStoryDialogue.cpp
        src/story_lua_flow.cpp
        src/story_lua_npc.cpp
        src/StoryNpcs.cpp
        src/SessionStoryStageLink.cpp
        src/SessionStoryMusicApi.cpp
        src/story_motion_lua.cpp
        src/StoryGameOrders.cpp
        src/StoryLock.cpp
        src/story_orders_bag.cpp
        src/story_orders_cards.cpp
        src/story_orders_date.cpp
        src/story_orders_field_items.cpp
        src/story_orders_map.cpp
        src/story_orders_partner.cpp
        src/SessionStoryProps.cpp
        src/story_scene_api.cpp
        src/StoryScenes.cpp
        src/StoryScenePorts.cpp
        src/story_scenes_rules.cpp
        src/story_routines/opening_routines.cpp
        src/story_routines/routine_angemon_pedestal.cpp
        src/story_routines/routine_animation_loop.cpp
        src/story_routines/routine_beetle_cup_entry.cpp
        src/story_routines/routine_boss_and_ending_loads.cpp
        src/story_routines/routine_card_shop.cpp
        src/story_routines/routine_clear_save.cpp
        src/story_routines/routine_close_text_box.cpp
        src/story_routines/routine_dirt_cart.cpp
        src/story_routines/routine_discard_item.cpp
        src/story_routines/routine_egg_box.cpp
        src/story_routines/routine_forget_moves.cpp
        src/story_routines/routine_gym.cpp
        src/story_routines/routine_item_keeper.cpp
        src/story_routines/routine_jukebox.cpp
        src/story_routines/routine_merit_shop.cpp
        src/story_routines/routine_money_box.cpp
        src/story_routines/routine_mood_bubble.cpp
        src/story_routines/routine_bird_transport.cpp
        src/story_routines/routine_boss_buildup.cpp
        src/story_routines/routine_new_game_menu.cpp
        src/story_routines/routine_object_animation.cpp
        src/story_routines/routine_remove_item.cpp
        src/story_routines/routine_remove_mist.cpp
        src/story_routines/routine_save_menu.cpp
        src/story_routines/routine_screen_shake.cpp
        src/story_routines/routine_white_fade.cpp
        src/story_routines/routine_shop.cpp
        src/story_routines/routine_shop_overlay.cpp
        src/story_routines/routine_shop_tally.cpp
        src/story_routines/routine_shop_job.cpp
        src/story_routines/routine_smoke_effect.cpp
        src/story_routines/routine_start_ending.cpp
        src/story_routines/routine_story_improvement.cpp
        src/story_routines/routine_tournament.cpp
        src/story_routines/routine_tournament_medal.cpp
        src/story_routines/routine_tournament_schedule.cpp
        src/story_routines/routine_toy_town.cpp
        src/story_routines/routine_trade_shop.cpp
        src/story_routines/routine_variable_at_start.cpp
        src/story_routines/screen_routines.cpp
    DEPS core assets audio scene ruleset field partner save evolution inventory battle story gym script fishing tournament curling shop_job carer weather modes randomizer versus net species
    # The story tests check the API against the Lua emitter and run its listings' reference.
    TEST_LIBS dwe::formats ${LUA_LIBRARIES})

# The tests read the game pack from the source tree.
if(TARGET dwe_session_tests)
    target_link_libraries(dwe_session_tests PRIVATE dwe_test_packs)
    target_compile_definitions(dwe_session_tests PRIVATE DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game"
                                                         DWE_SCHEMA_DIR="${PROJECT_SOURCE_DIR}/packages/content/schemas"
                                                         DWE_DOCS_DIR="${PROJECT_SOURCE_DIR}/apps/docs"
                                                         DWE_EXAMPLE_MOD="${PROJECT_SOURCE_DIR}/packages/testing/mods/example_mod"
                                                         DWE_SPECIES_EXAMPLES="${PROJECT_SOURCE_DIR}/packages/content/examples/species"
                                                         DWE_SESSION_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures"
                                                         DWE_WRITTEN_STORY="${CMAKE_CURRENT_SOURCE_DIR}/tests/data/written_story")
    # The field's test maps and rules.
    target_include_directories(dwe_session_tests PRIVATE "${PROJECT_SOURCE_DIR}/packages/game/field/tests")
    # The made-up tables of the systems' tests, as "packages/game/<system>/tests/fixture.hpp".
    target_include_directories(dwe_session_tests PRIVATE "${PROJECT_SOURCE_DIR}")
    # The reference interpreter of the story listings (story_lua_harness.hpp).
    target_include_directories(dwe_session_tests PRIVATE "${PROJECT_SOURCE_DIR}/packages/formats/tests")
    target_include_directories(dwe_session_tests SYSTEM PRIVATE ${LUA_INCLUDE_DIR})
endif()
