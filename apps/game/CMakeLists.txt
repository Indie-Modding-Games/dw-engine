# The game's sources but main.cpp, compiled once for the game and its tests.
dwe_add_app_core(game_core
    LAYER apps
    SOURCES
        src/ambience/ClipLoader.cpp
        src/ambience/NatureAmbience.cpp
        src/ambience/NatureVoices.cpp
        src/autotest/Autotest.cpp
        src/autotest/ActionQueue.cpp
        src/autotest/Conditions.cpp
        src/autotest/Controls.cpp
        src/autotest/HoldSchedule.cpp
        src/autotest/RouteParser.cpp
        src/autotest/RunLog.cpp
        src/autotest/StepContext.cpp
        src/autotest/StepNames.cpp
        src/autotest/StepParser.cpp
        src/autotest/StepReaders.cpp
        src/autotest/VirtualGamepad.cpp
        src/autotest/steps/CheckSteps.cpp
        src/autotest/steps/ControlSteps.cpp
        src/autotest/steps/MenuSteps.cpp
        src/autotest/steps/MouseSteps.cpp
        src/autotest/steps/WaitSteps.cpp
        src/autotest/steps/WalkSteps.cpp
        src/autotest/steps/WindowSteps.cpp
        src/battle_ground.cpp
        src/battle_scene_view.cpp
        src/battle/screen/BattleScreen.cpp
        src/battle/screen/BattleScreenExit.cpp
        src/battle/screen/BattleScreenRetreat.cpp
        src/battle/screen/BattleScreenThrow.cpp
        src/battle/screen/BattleScreenCoop.cpp
        src/battle/screen/BattleScreenDuel.cpp
        src/battle/screen/BattleCommands.cpp
        src/battle/screen/BattleFightTick.cpp
        src/battle/screen/BattleStances.cpp
        src/battle/screen/BattleNumbers.cpp
        src/battle/screen/BattleOpening.cpp
        src/battle/screen/BattleStart.cpp
        src/battle/screen/BattleVictory.cpp
        src/battle_trigger.cpp
        src/care_commands.cpp
        src/chart_requirements.cpp
        src/common.cpp
        src/content_mount.cpp
        src/core/content/EssentialContent.cpp
        src/core/content/MapSpawnCheck.cpp
        src/core/content/ModProbe.cpp
        src/core/content/MountReport.cpp
        src/control_json.cpp
        src/control_log.cpp
        src/control_socket.cpp
        src/coop/lobby/CoopCommands.cpp
        src/coop/lobby/CoopConnection.cpp
        src/coop/lobby/CoopHostSeats.cpp
        src/coop/hud/CoopHud.cpp
        src/coop/roam/CoopRoam.cpp
        src/coop/battles/BattleFigures.cpp
        src/coop/battles/BattleOffers.cpp
        src/coop/battles/BattleSpoils.cpp
        src/coop/battles/CoopBattlesGateway.cpp
        src/coop/battles/GuestBattleActions.cpp
        src/coop/battles/GuestBattleDocument.cpp
        src/coop/battles/GuestBattleHud.cpp
        src/coop/battles/GuestBattleScene.cpp
        src/coop/battles/GuestBattles.cpp
        src/coop/battles/HostBattles.cpp
        src/coop/battles/HostDuels.cpp
        src/coop/battle_view/CoopBattleView.cpp
        src/coop/battle_view/CoopBattleFrame.cpp
        src/coop/battle_view/CoopBattleThrows.cpp
        src/coop/battle_view/CoopBattleCues.cpp
        src/coop/battle_view/CoopBattleEffects.cpp
        src/coop/trades/CoopTrades.cpp
        src/coop/trades/CoopTradeCommands.cpp
        src/coop/trades/CoopTradeDocument.cpp
        src/coop/trades/CoopTradeMail.cpp
        src/coop/trades/CoopTradeBag.cpp
        src/coop/duels/CoopDuels.cpp
        src/coop/duels/CoopDuelView.cpp
        src/online/rooms/OnlineCoopRoom.cpp
        src/online/rooms/OnlineProfile.cpp
        src/online/rooms/OnlineSignalDirectory.cpp
        src/online/rooms/OnlineRoomCommands.cpp
        src/online/rooms/OnlineRooms.cpp
        src/online/rooms/OnlineRoomsSettings.cpp
        src/online/rooms/SampleRooms.cpp
        src/coop/lobby/CoopGuestProfile.cpp
        src/coop/lobby/CoopGuestReturn.cpp
        src/coop/lobby/CoopLobbyCommands.cpp
        src/coop/lobby/CoopLobbyGuest.cpp
        src/coop/lobby/CoopLobbyHost.cpp
        src/coop/lobby/CoopLobbyRoom.cpp
        src/coop/lobby/CoopLobbySpecies.cpp
        src/coop/lobby/CoopScreen.cpp
        src/coop/bridge/CoopGameplayBridge.cpp
        src/coop/bridge/CoopHostView.cpp
        src/coop/snapshot/CoopSnapshot.cpp
        src/coop/snapshot/CoopSnapshotInterpolation.cpp
        src/coop/roam/CoopMapPlayers.cpp
        src/coop/roam/CoopRoamMaps.cpp
        src/coop/battle_view/CoopLeadBattles.cpp
        src/coop/world/CoopWorld.cpp
        src/coop/world/CoopGuestShare.cpp
        src/coop/world/CoopGuestWorld.cpp
        src/coop/world/CoopHostBodies.cpp
        src/coop/world/CoopHostRoam.cpp
        src/coop/world/CoopHostShare.cpp
        src/coop/world/CoopHostWorld.cpp
        src/coop/world/CoopSync.cpp
        src/coop/training/CoopTraining.cpp
        src/coop/events/CoopEvents.cpp
        src/coop/world/CoopWorldState.cpp
        src/coop/world/CoopFigures.cpp
        src/coop/world/CoopRiders.cpp
        src/coop/roam/CoopNpcPresence.cpp
        src/coop/roam/CoopNpcMirror.cpp
        src/coop/world/CoopWorldScene.cpp
        src/coop/CoopFeature.cpp
        src/coop/trades/BulkTrades.cpp
        src/coop/world/CoopContacts.cpp
        src/online/OnlineFeature.cpp
        src/versus/VersusFeature.cpp
        src/curling_recruit_bar.cpp
        src/curling/match/CurlingHud.cpp
        src/curling/match/CurlingScreen.cpp
        src/curling/match/CurlingStage.cpp
        src/curling/match/CurlingStones.cpp
        src/curling/cup/CurlingCupRunner.cpp
        src/death/death/DeathCamera.cpp
        src/death/death/DeathDissolve.cpp
        src/death/death/DeathEffects.cpp
        src/death/death/DeathIris.cpp
        src/death/death/DeathLostLife.cpp
        src/death/death/DeathRebirth.cpp
        src/death/death/DeathScene.cpp
        src/death/death/DeathShards.cpp
        src/death/death/DeathStage.cpp
        src/death/death/EggIcon.cpp
        src/death/death/EggSkin.cpp
        src/death/death/RebirthEgg.cpp
        src/dev_assets_banner.cpp
        src/dev_views.cpp
        src/ending_effects.cpp
        src/ending_scene.cpp
        src/device_names.cpp
        src/evolution/scene/EvolutionBurst.cpp
        src/evolution/scene/EvolutionCamera.cpp
        src/evolution/scene/EvolutionCancel.cpp
        src/evolution/scene/EvolutionScene.cpp
        src/evolution_notice.cpp
        src/scene_sounds.cpp
        src/field_hud.cpp
        src/first_run/DiscStep.cpp
        src/first_run/file_dialog.cpp
        src/first_run/FirstRunLanguage.cpp
        src/first_run/FirstRunPanel.cpp
        src/first_run/first_run.cpp
        src/first_run/first_run_screen.cpp
        src/first_run/imgui_session.cpp
        src/first_run/install_driver.cpp
        src/first_run/problem_text.cpp
        src/first_run/text_tables.cpp
        src/first_run/texts.cpp
        src/first_run/typed_path.cpp
        src/platform/android/AndroidBridge.cpp
        src/launcher_choices/launcher_choices.cpp
        src/player_run.cpp
        src/touch/ImGuiTouchScroll.cpp
        src/touch/finger_events.cpp
        src/touch/HudTapTargets.cpp
        src/touch/minimap_tap.cpp
        src/touch/touch_action_rules.cpp
        src/touch/touch_controls_drawer.cpp
        src/touch_hud/icons/TouchHud.cpp
        src/touch_hud/TouchLayoutController.cpp
        src/touch_hud/TouchOptions.cpp
        src/touch_hud/TouchHudEdit.cpp
        src/tamer_look/TamerLookController.cpp
        src/tamer_look/NewGameLook.cpp
        src/touch/touch_icons.cpp
        src/touch/touch_pad_tap.cpp
        src/touch/touch_shapes.cpp
        src/ds_panel/ds_panel.cpp
        src/ds_panel/ds_panel_commands.cpp
        src/platform/android/AndroidActivity.cpp
        src/platform/android/DeviceSensors.cpp
        src/platform/android/Haptics.cpp
        src/platform/DeviceMotion.cpp
        src/platform/SafeArea.cpp
        src/frame_rate_cap.cpp
        src/text_input_focus.cpp
        src/launcher_hand_off.cpp
        src/battle_effect_bodies.cpp
        src/frame_stats.cpp
        src/App.cpp
        src/core/audio/StuckAudioExit.cpp
        src/core/console/ConsoleCommands.cpp
        src/core/input/InputShell.cpp
        src/core/settings/DisplayApply.cpp
        src/core/settings/DisplayOptions.cpp
        src/core/settings/BattleRewardOptions.cpp
        src/core/settings/MapLayersOptions.cpp
        src/core/settings/CardMotionOptions.cpp
        src/core/settings/CardFiguresOptions.cpp
        src/core/settings/NotebookStyleOptions.cpp
        src/core/settings/NeedBubbleOptions.cpp
        src/core/settings/StyleNotice.cpp
        src/core/settings/StyleOptions.cpp
        src/core/settings/CoopOptions.cpp
        src/core/settings/GameRuleOptions.cpp
        src/core/settings/OptionContents.cpp
        src/core/settings/SceneOptions.cpp
        src/core/settings/ChibiModeChanger.cpp
        src/core/settings/SettingsApply.cpp
        src/core/ui/UiBackends.cpp
        src/core/ui/UiDocuments.cpp
        src/core/ui/UiShell.cpp
        src/debug/MapOverlay.cpp
        src/flow/GameStarts.cpp
        src/flow/MovieFlow.cpp
        src/flow/NewGameFlow.cpp
        src/commands/SharedCommands.cpp
        src/commands/ToolCommands.cpp
        src/controls/ControlCapture.cpp
        src/controls/ControlsController.cpp
        src/flow/TitleController.cpp
        src/flow/TitleFlow.cpp
        src/loop/AppLoop.cpp
        src/loop/BlackBox.cpp
        src/loop/CommandDispatch.cpp
        src/loop/EventPump.cpp
        src/loop/FramePacer.cpp
        src/loop/FramePresenter.cpp
        src/loop/FrameStages.cpp
        src/loop/FrameTiming.cpp
        src/loop/FrameUpdate.cpp
        src/loop/MenuTick.cpp
        src/loop/PhoneSignals.cpp
        src/loop/PlayStep.cpp
        src/loop/TickStages.cpp
        src/loop/UiFrame.cpp
        src/net/CoopContext.cpp
        src/net/CoopLink.cpp
        src/net/CoopNames.cpp
        src/net/CoopRooms.cpp
        src/net/CoopSpeciesSync.cpp
        src/net/CoopRoomCommands.cpp
        src/net/CoopPeerSync.cpp
        src/net/CoopPlaySync.cpp
        src/net/CoopPresent.cpp
        src/net/VersusLink.cpp
        src/platform/AutoQuality.cpp
        src/platform/DeviceMemory.cpp
        src/platform/GameWindow.cpp
        src/platform/GraphicsNotice.cpp
        src/platform/GraphicsStart.cpp
        src/platform/PlatformShell.cpp
        src/present/MenuFigures.cpp
        src/present/PlayerSpecies.cpp
        src/remote/ControlActions.cpp
        src/remote/ControlLink.cpp
        src/remote/ControlLoads.cpp
        src/run/AppCore.cpp
        src/run/AppGame.cpp
        src/run/RunTools.cpp
        src/core/settings/UserConfig.cpp
        src/game_audio.cpp
        src/language.cpp
        src/map_debug_overlay.cpp
        src/map_preview.cpp
        src/danger_alert.cpp
        src/minimap_enemies.cpp
        src/minimap_items.cpp
        src/MinimapMarks.cpp
        src/MinimapPicture.cpp
        src/hd_scenery_setting.cpp
        src/core/settings/VolumeSetting.cpp
        src/minimap_setting.cpp
        src/display_settings.cpp
        src/core/display/GraphicsChanger.cpp
        src/core/display/GraphicsPresets.cpp
        src/software_mode.cpp
        src/walk_control.cpp
        src/battle_speed.cpp
        src/GameSpeed.cpp
        src/ScreenshotTaker.cpp
        src/stream/StreamDirector.cpp
        src/stream/StreamEffects.cpp
        src/stream/StreamInbox.cpp
        src/WalkAsRookie.cpp
        src/gym_batch.cpp
        src/flow/title/TitleOptions.cpp
        src/mode_options.cpp
        src/OwnOptions.cpp
        src/dev/tools/FreeExploration.cpp
        src/game_saves.cpp
        src/model_viewer.cpp
        src/movie_drawer.cpp
        src/movie_rules.cpp
        src/movie_screen.cpp
        src/movie/MovieClock.cpp
        src/movie/MoviePicture.cpp
        src/hangul_input.cpp
        src/flow/options/NamingBox.cpp
        src/flow/options/NamingGrid.cpp
        src/flow/options/NamingCursor.cpp
        src/flow/options/NamingLetters.cpp
        src/flow/options/NamingEditor.cpp
        src/flow/new_game/NewGameInterview.cpp
        src/flow/new_game/InterviewScene.cpp
        src/flow/new_game/InterviewBox.cpp
        src/flow/new_game/InterviewScript.cpp
        src/new_game_scene_rules.cpp
        src/options.cpp
        src/partner_events.cpp
        src/partner/menu/PartnerMenu.cpp
        src/calendar/CalendarPage.cpp
        src/notebook/NotebookPage.cpp
        src/collections/CollectionViews.cpp
        src/collections/MedalGridPublisher.cpp
        src/collections/CupListPublisher.cpp
        src/collections/CounterCupList.cpp
        src/partner/menu/PartnerBag.cpp
        src/player_chart.cpp
        src/player_city.cpp
        src/partner_portrait.cpp
        src/player_commands.cpp
        src/player_registry.cpp
        src/partner_tab.cpp
        src/pause_box.cpp
        src/partner_set_command.cpp
        src/story_set_command.cpp
        src/story_state_json.cpp
        src/play/BattleStart.cpp
        src/partner/PartnerMenuController.cpp
        src/play/RulesetSpecies.cpp
        src/play/session/PlayAmbience.cpp
        src/play/session/PlayChoices.cpp
        src/play/session/DevMenuFeed.cpp
        src/play/session/PlayConsole.cpp
        src/play/session/PlayController.cpp
        src/play/session/PlayControls.cpp
        src/play/session/PlayCoopBattles.cpp
        src/play/session/PlayCoopItems.cpp
        src/play/session/PlayCoopWorld.cpp
        src/play/session/PlayFeature.cpp
        src/play/session/PlayHudMarks.cpp
        src/play/session/PlayInputs.cpp
        src/play/session/PlayModes.cpp
        src/play/session/PlayParts.cpp
        src/play/session/PlayPresenter.cpp
        src/play/session/PlayQueries.cpp
        src/play/session/PlayReports.cpp
        src/play/session/PlaySettingRoutes.cpp
        src/play/session/PlaySettings.cpp
        src/play/session/PlayStartSettings.cpp
        src/play/session/PlayTick.cpp
        src/play/session/PlayView.cpp
        src/play/session/SessionCommands.cpp
        src/dev/control/ControlHostCommands.cpp
        src/dev/control/ControlKeys.cpp
        src/dev/control/ControlOutbox.cpp
        src/dev/control/ControlReplyFields.cpp
        src/dev/control/ControlRequest.cpp
        src/dev/control/ControlRequestFields.cpp
        src/dev/control/RemoteControl.cpp
        src/bug_report.cpp
        src/bug_reporter.cpp
        src/story/scenes/StorySceneGlue.cpp
        src/story/scenes/StoryBattles.cpp
        src/story/scenes/StoryPartnerScenes.cpp
        src/save_command.cpp
        src/save_flow.cpp
        src/saves.cpp
        src/slot_description.cpp
        src/screenshot.cpp
        src/session_start.cpp
        src/sign_dump.cpp
        src/figures/FigureTexture.cpp
        src/figures/ImageRegion.cpp
        src/figures/LaneGaits.cpp
        src/medal_figure.cpp
        src/save_figure.cpp
        src/save_indicator.cpp
        src/save/machine/SaveMachine.cpp
        src/save/machine/SaveMachineFlow.cpp
        src/gym/training/GymBatchBox.cpp
        src/gym/training/GymBoxes.cpp
        src/gym/training/GymCoopGate.cpp
        src/gym/training/GymCourse.cpp
        src/gym/training/GymPorts.cpp
        src/gym/training/GymRewards.cpp
        src/gym/training/GymScreen.cpp
        src/card_duel/CardDuelNotes.cpp
        src/card_duel/CardDuelChoices.cpp
        src/card_duel/CardDuelCommand.cpp
        src/card_duel/CardDuelPanel.cpp
        src/card_duel/CardDuelQuestion.cpp
        src/card_duel/CardDuelLesson.cpp
        src/card_duel/CardDuelPlan.cpp
        src/card_duel/CardDuelPlay.cpp
        src/card_duel/CardDuelSight.cpp
        src/card_duel/CardDuelLook.cpp
        src/card_duel/CardDuelBoardSettings.cpp
        src/card_duel/CardEffectTexts.cpp
        src/card_duel/CardDuelTable.cpp
        src/card_duel/CardDuelPresenter.cpp
        src/card_duel/CardDuelScreen.cpp
        src/card_duel/CardDuelActing.cpp
        src/card_duel/CardDuelHub.cpp
        src/card_duel/figures/FigureGeometry.cpp
        src/card_duel/figures/FigureStage.cpp
        src/card_duel/figures/LiveFigure.cpp
        src/card_duel/figures/DuelFigures.cpp
        src/card_duel/CardSoundPlayer.cpp
        src/card_duel/CardTableMusic.cpp
        src/card_duel/StoryCardDuel.cpp
        src/card_deck/DeckCards.cpp
        src/card_deck/CardPicker.cpp
        src/card_deck/DeckEditor.cpp
        src/card_deck/CardDeckMenu.cpp
        src/card_deck/CardDeckSettings.cpp
        src/card_deck/CardDeckScreen.cpp
        src/card_deck/QuickDecks.cpp
        src/card_market/CardPackOpening.cpp
        src/card_market/CardSpares.cpp
        src/card_market/CollectorText.cpp
        src/card_market/MarketCards.cpp
        src/card_market/CardMarketMenu.cpp
        src/card_market/CardMarketSettings.cpp
        src/card_market/CardMarketScreen.cpp
        src/shop/shops/CardShopScreen.cpp
        src/shop/shops/CardShopPresenter.cpp
        src/shop/shops/MeritShopPresenter.cpp
        src/shop/shops/MeritShopScreen.cpp
        src/money_box_screen.cpp
        src/inventory/bag/DiscardScreen.cpp
        src/coop/trades/TradePresenter.cpp
        src/coop/trades/TradeScreen.cpp
        src/core/ui/PlayerName.cpp
        src/core/ui/SkinCursor.cpp
        src/Composition.cpp
        src/routes/GameplayRoutes.cpp
        src/battle/BattleController.cpp
        src/battle/PlayBattleOrders.cpp
        src/SessionLifecycle.cpp
        src/SessionFeatures.cpp
        src/routes/SessionRoutes.cpp
        src/StoryBirdTransport.cpp
        src/world_map.cpp
        src/world_map_screen.cpp
        src/world_map/WorldMapArt.cpp
        src/world_map/WorldMapAtlas.cpp
        src/world_map/WorldMapCanvas.cpp
        src/world_map/WorldMapCard.cpp
        src/world_map/WorldMapCommands.cpp
        src/world_map/WorldMapDrawer.cpp
        src/world_map/WorldMapFriends.cpp
        src/world_map/WorldMapGround.cpp
        src/world_map/WorldMapInk.cpp
        src/world_map/WorldMapLabels.cpp
        src/world_map/WorldMapLetters.cpp
        src/world_map/WorldMapMarks.cpp
        src/world_map/WorldMapMist.cpp
        src/world_map/WorldMapNames.cpp
        src/world_map/WorldMapPainting.cpp
        src/world_map/WorldMapPanels.cpp
        src/world_map/WorldMapPlate.cpp
        src/world_map/WorldMapPlates.cpp
        src/world_map/WorldMapPointer.cpp
        src/world_map/WorldMapPoints.cpp
        src/world_map/WorldMapRoads.cpp
        src/world_map/WorldMapSearch.cpp
        src/world_map/WorldMapShow.cpp
        src/world_map/WorldMapSkin.cpp
        src/world_map/WorldMapSpots.cpp
        src/world_map/WorldMapStage.cpp
        src/world_map/WorldMapTold.cpp
        src/world_map/WorldMapTour.cpp
        src/inventory/field_items/ItemKeeperPresenter.cpp
        src/inventory/field_items/ItemKeeperScreen.cpp
        src/inventory/field_items/KeeperListView.cpp
        src/jukebox/music/JukeboxScreen.cpp
        src/shop/shops/ShopScreen.cpp
        src/shop/shops/StoryShopScreen.cpp
        src/shop/shops/ShopController.cpp
        src/shop/shops/ShopFlow.cpp
        src/shop/shops/ShopPresenter.cpp
        src/shop/shops/ShopVisit.cpp
        src/dev/tools/DevMenuFacts.cpp
        src/dev/tools/DevMenuScreen.cpp
        src/dev_tools.cpp
        src/sleep/sleep/SleepScreen.cpp
        src/sleep/sleep/SleepRun.cpp
        src/sleep/sleep/SleepField.cpp
        src/sleep_steps.cpp
        src/state_trace.cpp
        src/story/scenes/StoryFieldLink.cpp
        src/story/commands/StoryCommands.cpp
        src/story_text_rows.cpp
        src/story/text/StoryTextbox.cpp
        src/story/text/StoryPageText.cpp
        src/story_stage.cpp
        src/story_map_edits.cpp
        src/care/feeding/EggBoxScreen.cpp
        src/care/feeding/EggBoxSounds.cpp
        src/shop/shops/ShopHaggleScreen.cpp
        src/story_gym.cpp
        src/story_naming.cpp
        src/story_item_keeper.cpp
        src/story_shop.cpp
        src/arena_letters.cpp
        src/tournament/medals/StoryTournament.cpp
        src/tournament/medals/TournamentArenaStage.cpp
        src/tournament/arena/ArenaFighters.cpp
        src/tournament/medals/TournamentIntro.cpp
        src/tournament/medals/TournamentMatchShow.cpp
        src/tournament_bracket_screen.cpp
        src/tournament_match_screen.cpp
        src/tournament/bracket/TournamentScheduleScreen.cpp
        src/tournament/bracket/TournamentScheduleTexts.cpp
        src/field_care.cpp
        src/care/field/BinReach.cpp
        src/care/field/CareBins.cpp
        src/care/field/CareHint.cpp
        src/care/field/CareHud.cpp
        src/care/field/CareNotices.cpp
        src/care/field/CarePose.cpp
        src/care/field/CareTarget.cpp
        src/care/field/CareToasts.cpp
        src/care/field/FarmBubble.cpp
        src/inventory/field_items/FieldItemsScreen.cpp
        src/inventory/field_items/ItemDrawingsChoice.cpp
        src/field_numbers.cpp
        src/tournament/medals/AwardScreen.cpp
        src/fishing/fishing/FishingCameraView.cpp
        src/fishing/fishing/FishingController.cpp
        src/fishing/fishing/FishingNotices.cpp
        src/fishing/fishing/FishingScreen.cpp
        src/fishing/fishing/FishingWaterPrims.cpp
        src/fishing_look.cpp
        src/care/field/FieldToilet.cpp
        src/care/field/FieldPoop.cpp
        src/field_story_props.cpp
        src/story/props/StoryCharacters.cpp
        src/story/props/LedgeFall.cpp
        src/story/props/LedgeRubble.cpp
        src/story/props/StoryLedgeFall.cpp
        src/story/props/StoryMapProps.cpp
        src/story/props/StoryMoodBubble.cpp
        src/boss_arrival_scene.cpp
        src/partner_walk_up.cpp
        src/partner/field/PraiseScoldCall.cpp
        src/rule_options.cpp
        src/care/feeding/FeedScene.cpp
        src/test_scene.cpp
        src/text_font_setting.cpp
        src/flow/title/TitleScreen.cpp
        src/flow/title/TitleSlots.cpp
        src/flow/title/TitleMenu.cpp
        src/flow/title/TitleNewGame.cpp
        src/flow/title/RandomizerStep.cpp
        src/new_game_mode.cpp
        src/new_game_randomizer.cpp
        src/dev/viewers/GamepadScript.cpp
        src/dev/viewers/MinimapWalkers.cpp
        src/dev/viewers/UiDemo.cpp
        src/dev/viewers/UiDemoContent.cpp
        src/dev/viewers/UiDemoFixtures.cpp
        src/dev/viewers/UiDemoMenu.cpp
        src/dev/viewers/UiDemoOptions.cpp
        src/dev/viewers/UiDemoState.cpp
        src/core/skins/UiAddonSetting.cpp
        src/core/skins/UiAddonUse.cpp
        src/core/skins/UiSkinSetting.cpp
        src/core/settings/UserSettings.cpp
        src/core/settings/UserSettingsFields.cpp
        src/versus/match/VersusArena.cpp
        src/versus/match/VersusArenaEnd.cpp
        src/versus/match/VersusArenaFight.cpp
        src/versus/match/VersusArenaIntro.cpp
        src/versus/match/VersusFlow.cpp
        src/versus/match/VersusFlowInput.cpp
        src/versus/match/VersusFlowSettings.cpp
        src/versus/match/VersusFlowTick.cpp
        src/versus/match/VersusLoopback.cpp
        src/versus/match/VersusScreen.cpp
        src/weather_ambience.cpp
        src/drawn_clips/DrawnClipsStart.cpp
        src/drawn_clips/DrawnClipsTries.cpp
    DEPS core platform audio video rhi assets localization animation render signs input input_gamepad input_touch script ui ui_rmlui ui_answers debug scene ruleset field partner save content session battle inventory screens story evolution gym fishing tournament curling shop_job carer weather ambience modes randomizer versus coop net ui_contract collections modules polish routing bird_transport_feature species field_feature field_scene shop_job_feature core_feature card_duel card_market world_chart)

# The linked UI backends (DWE_UI_BACKENDS) as a table of their static entries (core/ui/UiBackends.hpp).
set(ui_backend_rmlui dwe::ui_rmlui)
set(ui_backend_recording dwe::ui_backend)
foreach(entry IN LISTS DWE_UI_BACKEND_DIRS)
    if(NOT entry MATCHES "^([a-z0-9_]+)=(.+)$")
        message(FATAL_ERROR "DWE_UI_BACKEND_DIRS: ${entry} is not name=folder")
    endif()
    set(backend ${CMAKE_MATCH_1})
    add_subdirectory(${CMAKE_MATCH_2} ${PROJECT_BINARY_DIR}/ui_backends/${backend})
    set(ui_backend_${backend} ui_backend_${backend})
    list(APPEND DWE_UI_BACKENDS ${backend})
endforeach()
set(DWE_LINKED_UI_DECLARATIONS "")
set(DWE_LINKED_UI_ROWS "")
list(REMOVE_DUPLICATES DWE_UI_BACKENDS)
list(LENGTH DWE_UI_BACKENDS DWE_LINKED_UI_COUNT)
foreach(backend IN LISTS DWE_UI_BACKENDS)
    if(NOT DEFINED ui_backend_${backend})
        message(FATAL_ERROR "DWE_UI_BACKENDS: no UI backend named ${backend} (rmlui, recording or one of DWE_UI_BACKEND_DIRS)")
    endif()
    target_link_libraries(dwe_game_core PRIVATE ${ui_backend_${backend}})
    string(APPEND DWE_LINKED_UI_DECLARATIONS "extern \"C\" int dwe_ui_backend_entry_${backend}(std::uint32_t, "
        "const dwe_ui_host*, const dwe_ui_backend_api**, char*, std::uint32_t);\n")
    string(APPEND DWE_LINKED_UI_ROWS "    {.name = \"${backend}\", .entry = &dwe_ui_backend_entry_${backend}},\n")
endforeach()
file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/generated/LinkedUiBackends.cpp CONTENT [=[
// Generated by apps/game/CMakeLists.txt from DWE_UI_BACKENDS; do not edit.
#include <array>
#include <cstdint>

#include "core/ui/UiBackends.hpp"

@DWE_LINKED_UI_DECLARATIONS@
namespace dwe::app {

std::span<const ui::LinkedBackend> linkedUiBackends() {
  static constexpr std::array<ui::LinkedBackend, @DWE_LINKED_UI_COUNT@> Linked{{
@DWE_LINKED_UI_ROWS@  }};
  return Linked;
}

} // namespace dwe::app
]=] @ONLY)
target_sources(dwe_game_core PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated/LinkedUiBackends.cpp)
if(DWE_UI_PLUGINS)
    target_compile_definitions(dwe_game_core PRIVATE DWE_UI_PLUGINS=1)
else()
    target_compile_definitions(dwe_game_core PRIVATE DWE_UI_PLUGINS=0)
endif()

dwe_add_app(game
    LAYER apps
    SOURCES src/main.cpp
    CORE game_core
    OUTPUT_NAME dwe-game
    ANDROID_ACTIVITY)

dwe_add_shaders(dwe_game_core FILES shaders/test_scene.slang
                 shaders/movie_upscale.slang shaders/movie_sharpen.slang shaders/world_map.slang)

# The first start's screen asks for the player's disc before the game's UI has any content to draw with, so it uses
# Dear ImGui on the game's window and device (first_run/imgui_session.hpp).
find_package(imgui CONFIG REQUIRED)
target_link_libraries(dwe_game_core PRIVATE imgui::imgui)
# The control channel's TCP socket (control_socket.hpp) needs Winsock on Windows.
if(WIN32)
    target_link_libraries(dwe_game_core PUBLIC ws2_32)
    dwe_unity_exclude("winsock2.h and windows.h macros must not reach the sources after it" src/control_socket.cpp)
endif()

# A package's layout (packages/tooling/package_linux.sh): the game in bin/ next to dwx, and the team's and the UI's packs
# in packs/, where content::teamPacksFolder finds them. Installing drops the build tree's runtime path; a Linux package
# ships its own Vulkan loader in lib/, so the player needs none installed.
install(TARGETS game RUNTIME DESTINATION bin)
install(DIRECTORY ${PROJECT_SOURCE_DIR}/packages/content/packs/ DESTINATION packs)
install(DIRECTORY ${DWE_UI_PACKS}/ DESTINATION packs)
if(DWE_PACKAGE AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set_target_properties(game PROPERTIES INSTALL_RPATH "\$ORIGIN/../lib")
endif()
# The macOS package's Vulkan loader is in the application bundle's Contents/Frameworks (packages/tooling/package_macos.sh).
if(APPLE)
    set_target_properties(game PROPERTIES INSTALL_RPATH "@executable_path/../Frameworks")
endif()
# A Windows package's game opens no console window of its own; its output still goes wherever the launcher sends it.
if(WIN32 AND DWE_PACKAGE)
    target_link_options(game PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
endif()

# A package's bug reports (F12) name the commit it was built from; a development build asks git when a report is
# written. Only the file that reads it gets it: on the whole target, every commit would compile all of the game again
# instead of taking it from the compiler cache.
set(DWE_BUILD_COMMIT "" CACHE STRING "The commit a package's bug reports name; empty asks git")
if(DWE_BUILD_COMMIT)
    set_property(SOURCE src/bug_reporter.cpp APPEND PROPERTY COMPILE_DEFINITIONS DWE_BUILD_COMMIT="${DWE_BUILD_COMMIT}")
endif()

# The version a save file names as the game that wrote it.
target_compile_definitions(dwe_game_core PRIVATE DWE_GAME_VERSION="${PROJECT_VERSION}")
# A development build reads from the source tree, so editing reloads live; a package build (DWE_PACKAGE) names no
# folder of the build machine: it finds the team's packs next to the executable (content::teamPacksFolder) and its
# bug reports name DWE_BUILD_COMMIT. A package also starts with the developer tools off (dev_tools.hpp).
if(DWE_PACKAGE)
    target_compile_definitions(dwe_game_core PUBLIC DWE_PACKAGE)
endif()
# The co-op sync diagnostics (coop_sync.hpp) are a developer tool: a package leaves them out unless asked for.
if(DWE_PACKAGE)
    set(dwe_coop_sync_default OFF)
else()
    set(dwe_coop_sync_default ON)
endif()
option(DWE_COOP_SYNC "Build the co-op sync diagnostics (the coop_sync console command)" ${dwe_coop_sync_default})
if(NOT DWE_COOP_SYNC)
    target_compile_definitions(dwe_game_core PUBLIC DWE_NO_COOP_SYNC)
endif()
if(NOT DWE_PACKAGE)
    # A bug report names the commit of the source the game was built from (git describe in this folder).
    target_compile_definitions(dwe_game_core PRIVATE DWE_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
    # The test scene's script, which a package does not ship.
    target_compile_definitions(dwe_game_core PRIVATE DWE_GAME_SCRIPTS="${CMAKE_CURRENT_SOURCE_DIR}/scripts")
endif()

# The game's tests link its sources from game_core: the player's settings, the UI skin, the minimap, the save and
# place debug commands, the state trace, the control channel, the save flows, the battle and the UI API's reference.
if(BUILD_TESTING)
    file(GLOB_RECURSE game_test_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp)
    add_executable(dwe_game_tests ${game_test_sources})
    # lodepng: the UI tests' game pack fixture (packages/engine/ui_rmlui/tests) draws its stand-in images.
    find_package(lodepng CONFIG REQUIRED)
    # dwe_test_ui_packs: the classic UI's screens, which the screen tests show over the game pack.
    # dwe::ui_backend: the recording backend, which the UI shell's test runs on.
    target_link_libraries(dwe_game_tests PRIVATE dwe::game_core dwe_test_main dwe_signal_replay dwe_test_ui_packs
        dwe::ui_backend lodepng)
    # The session's test packs and made-up species (session_fixture.hpp), for the save debug command.
    # The tests' shared fixtures (pause_menu_ui.hpp...) for the tests in subfolders.
    target_include_directories(dwe_game_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
                                                      ${PROJECT_SOURCE_DIR}/packages/session/tests
                                                      # The systems' made-up tables, as
                                                      # "packages/game/<system>/tests/fixture.hpp".
                                                      ${PROJECT_SOURCE_DIR}
                                                      # The source-tree helpers the UI's game pack fixture uses.
                                                      ${PROJECT_SOURCE_DIR}/packages/engine/ui/tests)
    target_compile_definitions(dwe_game_tests PRIVATE
        DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game"
        # Every pack and test mod, whose skins the contract test walks.
        DWE_PACKS_DIR="${PROJECT_SOURCE_DIR}/packages/content/packs"
        DWE_TEST_MODS_DIR="${PROJECT_SOURCE_DIR}/packages/testing/mods"
        # The chaos test's optional content and its stand-in base tables (tests/core/content).
        DWE_SPECIES_EXAMPLES="${PROJECT_SOURCE_DIR}/packages/content/examples/species"
        DWE_STAND_IN_TABLES="${PROJECT_SOURCE_DIR}/apps/sim/tests/stand-in"
        # The autotest routes, which the route parser's test reads.
        DWE_AUTOTEST_ROUTES_DIR="${PROJECT_SOURCE_DIR}/packages/testing/autotest"
        DWE_UI_EXAMPLES_DIR="${PROJECT_SOURCE_DIR}/packages/content/examples/ui-addons"
        DWE_SKIN_TEST_PACK="${PROJECT_SOURCE_DIR}/packages/testing/mods/ui_skin/test_contrast"
        # The UI API's JSON list and Lua definitions, which the contract test checks.
        DWE_SCHEMA_DIR="${PROJECT_SOURCE_DIR}/packages/content/schemas")
    dwe_apply_options(dwe_game_tests)
    dwe_add_to_package(dwe_game_tests)
    _dwe_add_tests(game dwe_game_tests 12 ${game_test_sources})
    # The chaos test on its own too, for CI's named step (D11).
    add_test(NAME game.chaos COMMAND dwe_game_tests "--test-case=chaos:*")
    dwe_label_tests(game.chaos)
    # The game itself, which no test program starts: a development view draws a frame on the software Vulkan driver.
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        add_test(NAME game.test-scene COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/tests/dev/first_frame_test.sh
            $<TARGET_FILE:game> ${DWE_SKIPPED_TEST_EXIT_CODE} --test-scene)
        set_tests_properties(game.test-scene PROPERTIES TIMEOUT 150 SKIP_RETURN_CODE ${DWE_SKIPPED_TEST_EXIT_CODE})
        dwe_label_tests(game.test-scene)
    endif()
endif()
