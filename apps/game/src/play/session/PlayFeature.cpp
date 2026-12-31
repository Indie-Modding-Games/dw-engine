#include <BattleAdapter.hpp>
#include <CardsAdapter.hpp>
#include <CoreError.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <DebugUi.hpp>
#include <EvolutionAdapter.hpp>
#include <FieldFeature.hpp>
#include <FieldParts.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <OnlineContent.hpp>
#include <RhiDevice.hpp>
#include <Ruleset.hpp>
#include <SessionFieldFacts.hpp>
#include <ShopJobAdapter.hpp>
#include <ShopJobRulesPanel.hpp>
#include <StoryAdapter.hpp>
#include <StoryFigures.hpp>
#include <StoryGameOrders.hpp>
#include <StoryScenes.hpp>
#include <Ui.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Composition.hpp"
#include "app_flow.hpp"
#include "battle_ground.hpp"
#include "boss_arrival_scene.hpp"
#include "care/feeding/EggBoxScreen.hpp"
#include "care/field/CareMenu.hpp"
#include "care/field/FieldPoop.hpp"
#include "chart_requirements.hpp"
#include "coop/trades/BulkTrades.hpp"
#include "coop/world/CoopContacts.hpp"
#include "core/settings/StyleOptions.hpp"
#include "core/settings/UserSettings.hpp"
#include "core/ui/Messages.hpp"
#include "core/ui/ScreenRoutes.hpp"
#include "curling/match/CurlingScreen.hpp"
#include "death/death/DeathScene.hpp"
#include "dev/tools/FreeExploration.hpp"
#include "field_care.hpp"
#include "field_story_props.hpp"
#include "fishing/fishing/FishingScreen.hpp"
#include "flow/options/NamingBox.hpp"
#include "flow/title/TitleScreen.hpp"
#include "inventory/field_items/FieldItemsScreen.hpp"
#include "inventory/field_items/ItemKeeperScreen.hpp"
#include "jukebox/music/JukeboxScreen.hpp"
#include "mode_options.hpp"
#include "movie_rules.hpp"
#include "options.hpp"
#include "partner/menu/PartnerMenu.hpp"
#include "play/BattleStart.hpp"
#include "play/PlayRoutes.hpp"
#include "play/RulesetSpecies.hpp"
#include "play/session/PlayChoices.hpp"
#include "play/session/PlayContext.hpp"
#include "play/session/PlayHudMarks.hpp"
#include "play/session/PlayParts.hpp"
#include "play/session/PlayQueries.hpp"
#include "play/session/PlaySession.hpp"
#include "play/session/PlaySettings.hpp"
#include "play/session/PlayStartSettings.hpp"
#include "player_chart.hpp"
#include "save_indicator.hpp"
#include "session_start.hpp"
#include "shop/shops/ShopHaggleScreen.hpp"
#include "shop/shops/ShopScreen.hpp"
#include "sleep/sleep/SleepScreen.hpp"
#include "story/scenes/StoryFieldLink.hpp"
#include "story/scenes/StorySceneGlue.hpp"
#include "story/text/StoryTextbox.hpp"
#include "story_map_edits.hpp"
#include "story_set_command.hpp"
#include "tamer_look/TamerLookController.hpp"
#include "tournament/bracket/TournamentScheduleScreen.hpp"
#include "tournament/medals/AwardScreen.hpp"
#include "tournament_bracket_screen.hpp"
#include "world_map_screen.hpp"

namespace dwe::app {

namespace {

// Logs which ruleset the game plays with, and where each of its sections comes from.
void logRuleset(const ruleset::Ruleset& rules) {
  std::string sections;
  for (const auto& [name, section] : rules.sections()) {
    if (!sections.empty()) {
      sections += messages::ListSeparator;
    }
    sections += core::formatMessage(messages::RulesetSection, name, section.owner);
  }
  const ruleset::RulesetInfo& info = rules.info();
  core::logInfo("{}", core::formatMessage(messages::RulesetActive, info.id, info.version,
                                          info.name.english(), sections));
}

void wireStory(PlayParts& parts) {
  PlayCore& core = parts.core;
  session::GameSession& session = *parts.core.game.session;
  if (parts.core.game.systems.world.story != nullptr) {
    parts.story.storyTextbox.emplace(core.ui, *parts.core.game.systems.world.story, session,
                                     parts.core.game.systems.services.cardMarket);
  }
  session.field().attachField(parts.core.scene->field());
  // map.c: isInDaytimeTransition: the field's time-of-day fade holds the evolution checks.
  parts.core.game.systems.raising.evolution->parts().sources.setDaytimeFade([&parts] {
    return parts.core.scene != nullptr &&
           parts.core.scene->parts().look.timeOfDayLight.daytimeFadeRunning();
  });
  parts.core.game.systems.world.story->npcs().attachNpcs(&parts.core.scene->field().npcs());
  parts.story.storyLink =
      std::make_unique<StoryFieldLink>(*parts.core.game.systems.world.story, *parts.core.scene,
                                       &parts.core.composition.modules().events);
  parts.story.storyLink->setCoopMapGate(parts.coop.coopMapGate);
  if (parts.core.game.systems.world.scenes != nullptr) {
    parts.story.storyLink->followScreens(&parts.core.game.systems.world.scenes->screens());
  }
  parts.scenes.storyScenes.attach(
      StoryScreens{.shop = parts.core.game.systems.services.shop,
                   .itemKeeper = parts.core.game.systems.services.itemKeeper,
                   .gym = &parts.menus.gymScreen,
                   .tournament = parts.core.game.systems.raising.tournament,
                   .session = &session,
                   .bracket = &parts.venues.bracketScreen,
                   .match = &parts.venues.matchScreen,
                   .battle = parts.core.game.systems.raising.battle,
                   .species = parts.core.species.table(),
                   .eggBox = &parts.story.eggBoxScreen,
                   .shopHaggle = &parts.menus.shopHaggleScreen,
                   .discard = &parts.menus.discardScreen,
                   .jukebox = &parts.menus.jukeboxScreen,
                   .notebook = &parts.story.notebookPage,
                   .schedule = &parts.venues.scheduleScreen,
                   .trade = &parts.venues.tradeScreen,
                   .counters = {.cardShop = &parts.venues.cardShopScreen,
                                .cardMarket = &parts.venues.cardMarketScreen,
                                .meritShop = &parts.venues.meritShopScreen,
                                .moneyBox = &parts.venues.moneyBoxScreen,
                                .cardDuel = &parts.story.cardDuel},
                   .saveMachine = &parts.story.saveMachine,
                   .partners = {.death = &parts.story.deathScene,
                                .curling = &parts.field.curlingScreen,
                                .boss = &parts.scenes.bossArrival,
                                .ending = &parts.story.endingScene}});
  parts.venues.scheduleScreen.setCurlingCups(&parts.field.curlingCup);
  parts.menus.itemKeeperScreen.setSpecies(parts.core.species.table());
  parts.menus.discardScreen.setSpecies(parts.core.species.table());
  parts.menus.shopScreen.setSpecies(parts.core.species.table());
  parts.core.composition.modules().events.subscribe<PartnerSceneEnded>(parts.scenes.storyScenes);
  parts.core.composition.modules().events.subscribe<SaveMachineClosed>(parts.scenes.storyScenes);
  parts.core.composition.modules().events.subscribe<BattleEnded>(parts.scenes.storyScenes);
  parts.core.composition.modules().events.subscribe<StoryBattleHeld>(parts.coop);
  parts.core.composition.modules().events.subscribe<StoryBattleHanded>(parts.coop);
  parts.menus.shopJobRules.setClosed([&parts] { parts.menus.shopHaggleScreen.refocus(); });
  parts.venues.tradeScreen.setSpecies(parts.core.species.table());
  parts.core.composition.session().start(
      {.session = *parts.core.game.session,
       .birdTransport = parts.core.game.systems.services.birdTransport,
       .sound = parts.core.game.session->audio().sound(),
       .storyLock = parts.core.game.systems.world.story != nullptr
                        ? &parts.core.game.systems.world.story->lock()
                        : nullptr,
       .species = parts.core.species.table()});
  parts.scenes.storyScenes.attachBirdTransport(&parts.core.composition.session().birdTransport());
}

void addRoutes(PlayParts& parts, PlayController& controller, PlaySettingRoutes& settings) {
  if (auto added = addPlayRoutes(
          parts.core.composition.session(), controller, parts.hud.partnerMenuRoutes,
          parts.story.eggBoxScreen, parts.menus.discardScreen, parts.field.fieldItemsScreen,
          parts.story.saveMachine, parts.story.sleepScreen, parts.venues.scheduleScreen,
          parts.scenes.freeExploration, parts.field.praiseScold, parts.scenes.feedScene,
          parts.scenes.fieldPoop, parts.scenes.fieldToilet, parts.venues.worldMapScreen.commands());
      !added) {
    core::logError("game: the play's routes: {}", added.error().message);
  }
  if (auto added = addScreenRoutes(
          parts.core.composition.session(), parts.menus.devMenu, parts.menus.shopJobRules,
          parts.menus.shopHaggleScreen, parts.menus.shopScreen, parts.menus.itemKeeperScreen,
          parts.menus.jukeboxScreen, parts.story.notebookPage, parts.venues.tradeScreen,
          parts.venues.cardShopScreen, parts.venues.cardMarketScreen, parts.venues.meritShopScreen,
          parts.field.awardScreen, parts.field.fishingScreen);
      !added) {
    core::logError("game: the play's screen routes: {}", added.error().message);
  }
  if (auto added = settings.addTo(parts.core.composition.session()); !added) {
    core::logError("game: the play's option routes: {}", added.error().message);
  }
  controller.attach();
}

void wireScreens(PlayParts& parts) {
  PlayCore& core = parts.core;
  session::GameSession& session = *parts.core.game.session;
  parts.scenes.storyProps.setSpecies(parts.core.species.table());
  parts.scenes.storyProps.setEffectRules(
      parts.core.game.systems.raising.battle != nullptr
          ? parts.core.game.systems.raising.battle->tables().effectRules()
          : nullptr);
  parts.scenes.storyProps.setBossArrival(&parts.scenes.bossArrival);
  parts.scenes.bossArrival.setSound(session.audio().sound());
  parts.venues.cardShopScreen.setSpecies(parts.core.species.table());
  parts.venues.cardMarketScreen.setSpecies(parts.core.species.table());
  parts.venues.meritShopScreen.setSpecies(parts.core.species.table());
  if (parts.core.game.systems.raising.cards != nullptr) {
    parts.core.game.systems.raising.cards->setDigimon(parts.core.species.table());
  }
  if (parts.core.game.systems.raising.poopCare != nullptr &&
      parts.core.game.systems.raising.poop != nullptr) {
    parts.field.fieldCare = std::make_unique<FieldCare>(
        session, *parts.core.game.systems.raising.poopCare, *parts.core.game.systems.raising.poop,
        core.ui, session.audio().sound());
    parts.field.fieldCare->loadBins(core.files);
    parts.field.fieldCare->setNames(parts.core.species.table(),
                                    &parts.core.game.systems.raising.inventory->items());
    if (const auto& rules = parts.core.game.systems.raising.fieldItems->rules(); rules) {
      parts.field.fieldCare->setPickup(rules->pickupPlayerClip, rules->pickupSound);
    }
    parts.scenes.fieldPoop.setCare(parts.core.game.systems.raising.poopCare);
  }
  if (auto newGameScene =
          loadNewGameSceneRules(core.files, session.rules().store().current().id())) {
    parts.scenes.namingBox =
        std::make_unique<NamingBox>(core.ui, std::move(newGameScene->naming), newGameScene->sounds);
    parts.scenes.namingBox->setSound(session.audio().sound());
    parts.scenes.namingBox->choose(namingChoicesOf(core.userSettings.ui));
    parts.scenes.storyScenes.attachNaming(parts.scenes.namingBox.get(), &session);
  }
  // A loaded game's partner may be another species than the game pack's partner model.
  // The others of a co-op game may not have this player's installed species.
  const std::vector<std::string> notWild =
      parts.coop.coopGame ? session::installedSpecies(core.files) : std::vector<std::string>{};
  parts.core.species.attachTo(*parts.core.scene, parts.core.game.systems.raising.evolution,
                              parts.core.game.systems.world.climate, notWild,
                              parts.core.composition.modules().report);
  if (auto shown = parts.core.scene->parts().actors.speciesModels.showPartnerSpecies(
          session.care().partnerView().species);
      !shown) {
    core::logWarning("{}", core::formatMessage(messages::PartnerModelNotShown,
                                               session.care().partnerView().species,
                                               shown.error().message));
  }
  if (auto worn = parts.core.scene->parts().actors.speciesModels.showTamerLook(); !worn) {
    core::logWarning("tamer look: {}", worn.error().message);
  }
}

// A new game keeps its mode's start options for itself; a co-op guest plays the host's.
void startOwnOptions(const PlayContext& context, const PlayStart& start,
                     session::GameSession& session) {
  if (start.load || start.coopGuest()) {
    return;
  }
  if (const game::modes::GameMode* mode = modeOf(context.modes, session); mode != nullptr) {
    session.rules().setOwnOptions(mode->start);
  }
}

assets::MapArt mapArtOf(const PlayContext& context, const session::GameSession& session) {
  const auto& own = session.rules().ownOptions();
  if (const auto found = std::ranges::find(own, MapArtSetting, &game::modes::OptionPin::option);
      found != own.end()) {
    return app::mapArtOf(found->value);
  }
  return context.userSettings != nullptr ? app::mapArtOf(context.userSettings->ui.mapArt)
                                         : assets::MapArt::Classic;
}

PlayContext withSaveContent(PlayContext context, const PlayStart& start) {
  if (auto own = saveContent(*context.files, *context.options, context.keepsSaves, start)) {
    context.files = own.get();
    context.saveFiles = std::move(own);
  }
  return context;
}

// A new game on the original chain starts where the story's opening runs (story_scenes).
std::optional<session::NewGameStart> newGameStartOf(const GameStart& game, const Options& options,
                                                    const PlayStart& start) {
  return !start.load && !options.startMap && game.systems.world.scenes != nullptr
             ? game.systems.world.scenes->newGameStart()
             : std::nullopt;
}

} // namespace

core::Result<std::unique_ptr<PlaySession>> PlaySession::create(const PlayContext& services,
                                                               const PlayStart& start) {
  const Options& options = *services.options;
  const PlayContext context = withSaveContent(services, start);
  auto game = startGame(*context.files, options, context.keepsSaves, start, context.sound);
  if (!game) {
    return std::unexpected{game.error()};
  }
  session::GameSession& session = *game->session;
  startOwnOptions(context, start, session);
  if (context.composition != nullptr) {
    reportSaveFallbacks(*game, context.composition->modules().report);
  }
  logRuleset(session.rules().store().current());
  if (context.ui != nullptr) {
    publishRulesetChart(*context.ui, *context.files, session.rules().store().current());
    const std::optional<TamerLookBook> looks = readTamerLooks(*context.files);
    context.ui->setSetting(TamerLookOfferedSetting, looks.has_value() && !looks->parts.empty());
  }
  // A loaded game starts where it was saved, unless --start says otherwise.
  const std::optional<session::FieldPlace> savedPlace =
      options.startMap ? std::nullopt : session.field().savedPlace();
  const auto newGameStart = newGameStartOf(*game, options, start);
  auto scene = FieldFeature::create(
      *context.renderer, *context.files,
      {.startMap = savedPlace ? std::optional{savedPlace->map} : options.startMap,
       .startExit = options.startExit,
       .startAt = savedPlace ? std::optional{savedPlace->spawn} : std::nullopt,
       .startPartnerAt = savedPlace ? savedPlace->partner : std::nullopt,
       .startOriginalMap =
           newGameStart ? std::optional{newGameStart->map} : std::optional<std::int32_t>{},
       .startOriginalExit = newGameStart ? newGameStart->exit : 0,
       .clock = &session.clock(),
       .time = options.time,
       .facts = session::fieldGuardFacts(*game->session, game->systems.raising.inventory,
                                         game->systems.raising.tools, *game->systems.world.story),
       .writeTrigger = session::fieldTriggerWriter(*game->systems.world.story),
       .mapArt = mapArtOf(context, session),
       .shortOfMemory = context.userSettings != nullptr && context.userSettings->maps.shortOfMemory,
       .figures = &game->systems.world.figures->store(),
       .upscaleCache = context.upscaleCache,
       .drawnClips = context.drawnClips});
  if (!scene) {
    return std::unexpected{scene.error()};
  }
  // The NPCs a battle took off before the save stay off, as if the game had never left the map.
  if (savedPlace && !savedPlace->goneNpcs.empty() &&
      (*scene)->field().terrain().mapId() == savedPlace->map) {
    (*scene)->field().npcs().absences().keepOffUntilReload(savedPlace->goneNpcs);
  }
  // dwe saves anywhere: a wild enemy the map spawns where the player was saved moves him aside.
  if (savedPlace) {
    (*scene)->field().actors().spacing().yieldOnLoad();
  }
  (*scene)->parts().look.timeOfDayLight.shareClock(start.coop());
  const bool cleared = start.load.has_value() && session.progress().gameCleared();
  auto owned = std::make_unique<PlayParts>(context, std::move(*game), std::move(*scene));
  owned->coop.coopGame = start.coop();
  auto play = std::make_unique<PlaySession>(Key{}, std::move(owned));
  PlayParts& parts = *play->owned_;
  parts.coop.coopGuest = start.coopGuest();
  playing::publishBattleSystem(parts);
  // Co-op (docs/architecture/coop-training.md): one clock for the world, the host's.
  session.world().shareClock(start.coopGuest() ? session::ClockShare::Guest
                             : start.coop()    ? session::ClockShare::Host
                                               : session::ClockShare::Own);
  // Co-op (#357): a guest's chest or ground take waits for the host's word.
  parts.field.fieldItemsScreen.setCoop(start.coop(), start.coopGuest());
  parts.scenes.fieldPoop.setCoopGuest(start.coopGuest());
  if (parts.field.fieldCare != nullptr) {
    parts.core.game.systems.raising.poopCare->cleanup().setCoop(start.coop());
    parts.field.fieldCare->setCoopGuest(start.coopGuest() ? &parts.scenes.fieldPoop.pileShare()
                                                          : nullptr);
  }
  if (cleared) {
    // main.c: main, MAIN_STATE 2: a game saved after the ending plays ED2 before its field.
    core::logDebug("[port:save] main (main.c:3474): a finished game, its movie first");
    parts.flags.loadedFinishedGame = true;
  }
  return play;
}

PlaySession::PlaySession(Key /*key*/, std::unique_ptr<PlayParts> parts)
    : PlayView(*parts), PlayHolds(*parts), PlayReports(*parts), PlayInputs(*parts),
      PlayControls(*parts), PlayModes(*parts), PlayCoopWorld(*parts), PlayCoopPresence(*parts),
      PlayCoopBattles(*parts), PlayCoopItems(*parts), PlayWorldMap(*parts),
      owned_(std::move(parts)), tick_(*owned_), presenter_(*owned_), controller_(*owned_),
      settingRoutes_(*owned_) {
  wireStory(*owned_);
  addRoutes(*owned_, controller_, settingRoutes_);
  wireScreens(*owned_);
  playing::applyStartSettings(*owned_);
  playing::startWorld(*owned_);
}

PlaySession::~PlaySession() {
  PlayParts& parts = *owned_;
  parts.core.composition.modules().events.unsubscribe(parts.scenes.storyScenes);
  parts.core.composition.modules().events.unsubscribe(parts.coop);
  controller_.detach();
  parts.scenes.storyScenes.attachBirdTransport(nullptr);
  parts.core.composition.session().end();
  parts.core.ui.setSetting(BattleSystemSetting, std::string{game::modes::DefaultBattle});
  parts.core.ui.setSetting(std::string{OptionsLockedPrefix} + std::string{BattleSystemSetting},
                           true);
  // The frames in flight may still draw the field's textures.
  parts.core.device.waitIdle();
  parts.core.debugUi.tuning().detach();
  parts.core.game.session->field().detachField();
  parts.core.game.systems.raising.evolution->parts().sources.setDaytimeFade({});
  parts.story.storyLink.reset();
  parts.core.game.systems.world.story->npcs().attachNpcs(nullptr);
  for (const std::string_view document : {std::string_view{"hud"},
                                          BattleDocument,
                                          PartnerMenuDocument,
                                          DestinationChoiceDocument,
                                          SleepMenuDocument,
                                          DialogDocument,
                                          ShopMenuDocument,
                                          ItemKeeperDocument,
                                          DiscardMenuDocument,
                                          JukeboxDocument,
                                          TournamentScheduleDocument,
                                          TournamentBracketDocument,
                                          TournamentMatchDocument,
                                          TradeMenuDocument,
                                          CardShopDocument,
                                          MeritShopDocument,
                                          FieldItemNoticeDocument,
                                          AwardNoticeDocument,
                                          FishingBaitDocument,
                                          FishingNoticeDocument,
                                          FishingHudDocument,
                                          CurlingHudDocument,
                                          EggBoxDocument,
                                          ShopHaggleDocument,
                                          ShopJobRulesDocument,
                                          NamingBoxDocument,
                                          LivesBoxDocument,
                                          features::bird_transport::BirdTransportDocument,
                                          MoneyBoxDocument,
                                          WorldMapDocument,
                                          CareHudDocument,
                                          CareMenuDocument,
                                          CareAchievementsDocument}) {
    parts.core.ui.hide(document);
  }
}

} // namespace dwe::app
