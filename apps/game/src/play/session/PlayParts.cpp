#include "play/session/PlayParts.hpp"

#include <FieldFeature.hpp>
#include <InventoryAdapter.hpp>
#include <ShopJobBar.hpp>
#include <ShopJobRulesPanel.hpp>

#include <functional>
#include <memory>
#include <optional>
#include <utility>

#include "Composition.hpp"
#include "ambience/NatureAmbience.hpp"
#include "battle/screen/BattleScreen.hpp"
#include "battle_ground.hpp"
#include "boss_arrival_scene.hpp"
#include "care/feeding/EggBoxScreen.hpp"
#include "care/feeding/FeedScene.hpp"
#include "care/field/FieldPoop.hpp"
#include "care/field/FieldToilet.hpp"
#include "chart_requirements.hpp"
#include "coop/trades/BulkTrades.hpp"
#include "core/settings/UserSettings.hpp"
#include "curling/match/CurlingScreen.hpp"
#include "death/death/DeathScene.hpp"
#include "dev/tools/DevMenuScreen.hpp"
#include "dev/tools/FreeExploration.hpp"
#include "evolution/scene/EvolutionScene.hpp"
#include "field_care.hpp"
#include "field_hud.hpp"
#include "field_story_props.hpp"
#include "fishing/fishing/FishingScreen.hpp"
#include "gym/training/GymScreen.hpp"
#include "inventory/field_items/FieldItemsScreen.hpp"
#include "inventory/field_items/ItemKeeperScreen.hpp"
#include "jukebox/music/JukeboxScreen.hpp"
#include "mode_options.hpp"
#include "options.hpp"
#include "partner/PartnerMenuController.hpp"
#include "partner/field/PraiseScoldCall.hpp"
#include "partner/menu/PartnerMenu.hpp"
#include "play/RulesetSpecies.hpp"
#include "play/session/PlayChoices.hpp"
#include "play/session/PlayContext.hpp"
#include "play/session/PlayHudMarks.hpp"
#include "play/session/PlayQueries.hpp"
#include "play/session/PlaySettings.hpp"
#include "routes/GameplayRoutes.hpp"
#include "save/machine/SaveMachine.hpp"
#include "save_indicator.hpp"
#include "session_start.hpp"
#include "shop/shops/ShopHaggleScreen.hpp"
#include "shop/shops/ShopScreen.hpp"
#include "sleep/sleep/SleepScreen.hpp"
#include "story/scenes/StoryFieldLink.hpp"
#include "story/scenes/StorySceneGlue.hpp"
#include "story/text/StoryTextbox.hpp"
#include "tournament/bracket/TournamentScheduleScreen.hpp"
#include "tournament/medals/AwardScreen.hpp"
#include "tournament_bracket_screen.hpp"
#include "weather_ambience.hpp"
#include "world_map_screen.hpp"

namespace dwe::app {

PlayCore::PlayCore(const PlayContext& services, GameStart started,
                   std::unique_ptr<FieldFeature> field)
    : options(*services.options), saveFiles(services.saveFiles), files(*services.files),
      device(*services.device), ui(*services.ui), sound(services.sound), debugUi(*services.debugUi),
      userSettings(*services.userSettings), settingsFile(services.settingsFile),
      modes(services.modes), returnsToLauncher(services.returnsToLauncher),
      game(std::move(started)), scene(std::move(field)), species(files, *game.session),
      ownOptions(game.session->rules().ownOptions(), &ui),
      modeOptions(modeOf(modes, *game.session), &ui), composition(*services.composition) {}

PlayScenes::PlayScenes(PlayCore& core)
    : freeExploration(
          {.ui = &core.ui,
           .scene = core.scene.get(),
           .settings = &core.userSettings,
           .settingsFile = core.settingsFile},
          startFreeExploration(core.options.explore,
                               core.modeOptions.over(core.userSettings).app.freeExploration)),
      battleGround(*core.scene), battleScreen({.session = core.game.session.get(),
                                               .battle = core.game.systems.raising.battle,
                                               .inventory = core.game.systems.raising.inventory,
                                               .fieldItems = core.game.systems.raising.fieldItems,
                                               .ground = &battleGround,
                                               .scene = core.scene.get(),
                                               .species = core.species.table(),
                                               .files = &core.files,
                                               .ui = &core.ui,
                                               .events = &core.composition.modules().events}),
      storyScenes(&core.composition.modules().events),
      feedScene(*core.game.session, *core.game.systems.raising.inventory,
                *core.game.systems.raising.fieldItems, *core.scene),
      fieldToilet(*core.game.session, *core.game.systems.raising.fieldItems, *core.scene),
      fieldPoop(*core.game.session, *core.game.systems.raising.poop, *core.scene),
      storyProps(*core.scene), bossArrival(*core.scene, &core.composition.modules().events) {}

PlayHud::PlayHud(PlayCore& core, PlayScenes& scenes, std::function<void()> guardFactsChanged,
                 std::function<bool(bool)> gesture)
    : partnerMenu({.session = core.game.session.get(),
                   .inventory = core.game.systems.raising.inventory,
                   .species = core.species.table(),
                   .ui = &core.ui,
                   .battle = core.game.systems.raising.battle,
                   .story = core.game.systems.world.story,
                   .cards = core.game.systems.raising.cards,
                   .city = core.game.systems.world.city,
                   .evolution = core.game.systems.raising.evolution,
                   .weatherCare = core.game.systems.world.weatherCare,
                   .tools = core.game.systems.raising.tools,
                   .care = core.game.systems.raising.poopCare,
                   .feed = &scenes.feedScene}),
      partnerMenuRoutes({.menu = partnerMenu,
                         .battleBag = core.composition.battleBag(),
                         .changed = std::move(guardFactsChanged),
                         .gesture = std::move(gesture)}),
      chartRequirements(core.ui, core.game.systems.raising.evolution),
      fieldHud(core.ui, *core.game.session, core.game.systems.raising.inventory),
      shopJobBar(core.game.systems.world.scenes != nullptr
                     ? core.game.systems.world.scenes->rules().shopJob
                     : std::nullopt) {}

PlayStory::PlayStory(PlayCore& core)
    : sleepScreen(*core.game.session, core.ui, core.scene->field().rules().transition),
      saveMachine({.session = core.game.session.get(),
                   .ui = &core.ui,
                   .battle = core.game.systems.raising.battle,
                   .registry = core.game.systems.raising.registry,
                   .species = core.species.table(),
                   .city = core.game.systems.world.city,
                   .maps = core.scene->queries().mapTable(),
                   .scenes = core.game.systems.world.scenes,
                   .events = &core.composition.modules().events,
                   .rewind = core.game.systems.raising.partnerRewind}),
      evolutionScene({.session = core.game.session.get(),
                      .scene = core.scene.get(),
                      .species = core.species.table(),
                      .evolution = core.game.systems.raising.evolution,
                      .frameSeconds = core.scene->field().rules().transition.frameSeconds,
                      .fishing = core.game.systems.raising.fishing}),
      deathScene({.session = core.game.session.get(),
                  .scene = core.scene.get(),
                  .story = core.game.systems.world.story,
                  .scenes = core.game.systems.world.scenes,
                  .transition = core.scene->field().rules().transition,
                  .ui = &core.ui,
                  .species = core.species.table(),
                  .fishing = core.game.systems.raising.fishing,
                  .events = &core.composition.modules().events}),
      endingScene({.session = core.game.session.get(),
                   .scene = core.scene.get(),
                   .species = core.species.table(),
                   .frameSeconds = core.scene->field().rules().transition.frameSeconds,
                   .events = &core.composition.modules().events}),
      eggBoxScreen(*core.game.session, core.ui, core.files),
      cardDuel({.screen = core.composition.gameplay().cardDuel(),
                .adapter = core.game.systems.services.cardDuel,
                .files = &core.files,
                .builder = core.composition.gameplay().cardDeck(),
                .decks = core.game.systems.services.cardDecks}),
      notebookPage({.notebook = core.game.systems.world.notebook, .ui = &core.ui}) {}

PlayMenus::PlayMenus(PlayCore& core)
    : shopJobRules({.ui = &core.ui,
                    .job = core.game.systems.services.shopJob,
                    .scenes = core.game.systems.world.scenes,
                    .items = core.game.systems.raising.inventory != nullptr
                                 ? &core.game.systems.raising.inventory->items()
                                 : nullptr}),
      shopHaggleScreen({.ui = &core.ui,
                        .job = core.game.systems.services.shopJob,
                        .story = core.game.systems.world.story,
                        .species = core.species.table(),
                        .items = core.game.systems.raising.inventory != nullptr
                                     ? &core.game.systems.raising.inventory->items()
                                     : nullptr,
                        .rules = &shopJobRules,
                        .tournament = core.game.systems.raising.tournament}),
      gymScreen({.session = core.game.session.get(),
                 .story = core.game.systems.world.story,
                 .inventory = core.game.systems.raising.inventory,
                 .battle = core.game.systems.raising.battle,
                 .species = core.species.table(),
                 .scene = core.scene.get(),
                 .ui = &core.ui}),
      shopScreen({.session = core.game.session.get(),
                  .shop = core.game.systems.services.shop,
                  .ui = &core.ui,
                  .inventory = core.game.systems.raising.inventory}),
      devMenu(core.ui),
      itemKeeperScreen({.keeper = core.game.systems.services.itemKeeper, .ui = &core.ui}),
      discardScreen({.menu = core.game.systems.services.discardMenu,
                     .inventory = core.game.systems.raising.inventory,
                     .ui = &core.ui}),
      jukeboxScreen({.jukebox = core.game.systems.services.jukebox,
                     .session = core.game.session.get(),
                     .species = core.species.table(),
                     .ui = &core.ui}),
      collectionViews({.session = core.game.session.get(),
                       .ui = &core.ui,
                       .medals = core.game.systems.world.medals,
                       .tournament = core.game.systems.raising.tournament,
                       .species = core.species.table()}),
      calendarPage({.session = core.game.session.get(),
                    .ui = &core.ui,
                    .tournament = core.game.systems.raising.tournament,
                    .species = core.species.table()}) {}

PlayVenues::~PlayVenues() = default;

PlayVenues::PlayVenues(PlayCore& core)
    : scheduleScreen({.tournament = core.game.systems.raising.tournament,
                      .session = core.game.session.get(),
                      .story = core.game.systems.world.story,
                      .species = core.species.table(),
                      .ui = &core.ui}),
      bracketScreen({.tournament = core.game.systems.raising.tournament,
                     .session = core.game.session.get(),
                     .species = core.species.table(),
                     .ui = &core.ui}),
      matchScreen(&core.ui), tradeScreen({.trader = core.game.systems.services.itemTrader,
                                          .session = core.game.session.get(),
                                          .sound = core.game.session->audio().sound(),
                                          .ui = &core.ui}),
      bulkTrades({.trades = tradeScreen,
                  .merits = meritShopScreen,
                  .systems = core.game.systems,
                  .ui = core.ui,
                  .settings = core.userSettings,
                  .settingsFile = core.settingsFile}),
      worldMapScreen({.ui = &core.ui, .files = &core.files}),
      cardShopScreen({.shop = core.game.systems.services.cardShop, .ui = &core.ui}),
      cardMarketScreen({.market = core.game.systems.services.cardMarket,
                        .originals = core.game.systems.services.cardShop,
                        .duels = core.game.systems.services.cardDuel,
                        .decks = core.game.systems.services.cardDecks,
                        .builder = core.composition.gameplay().cardDeck(),
                        .files = &core.files,
                        .ui = &core.ui}),
      meritShopScreen({.shop = core.game.systems.services.meritShop,
                       .session = core.game.session.get(),
                       .ui = &core.ui}),
      moneyBoxScreen({.shop = core.game.systems.services.shop, .ui = &core.ui}) {}

PlayField::PlayField(PlayCore& core)
    : fieldItemsScreen(*core.game.systems.raising.fieldItems, *core.game.systems.raising.inventory,
                       core.ui, core.game.session->audio().sound()),
      awardScreen(core.game.systems.world.medals, *core.game.session, core.ui,
                  core.game.session->audio().sound()),
      praiseScold(*core.game.session, core.ui),
      fishingScreen(*core.game.systems.raising.fishing, *core.game.systems.raising.inventory,
                    *core.game.session, core.ui, core.game.session->audio().sound(),
                    core.game.systems.world.story),
      curlingScreen(*core.game.systems.raising.curling, *core.game.session, core.ui,
                    core.game.session->audio().sound(), &core.composition.modules().events),
      curlingCup({.screen = &curlingScreen,
                  .curling = core.game.systems.raising.curling,
                  .session = core.game.session.get(),
                  .tournament = core.game.systems.raising.tournament,
                  .story = core.game.systems.world.story,
                  .record = core.game.systems.world.collections,
                  .ui = &core.ui}) {}

PlayParts::PlayParts(const PlayContext& context, GameStart game,
                     std::unique_ptr<FieldFeature> scene)
    : core(context, std::move(game), std::move(scene)), scenes(core),
      hud(
          core, scenes, [this] { flags.guardFactsChanged = true; },
          [this](bool scold) { return field.praiseScold.play(scold); }),
      story(core), menus(core), venues(core), field(core) {}

PlayParts::~PlayParts() = default;

} // namespace dwe::app
