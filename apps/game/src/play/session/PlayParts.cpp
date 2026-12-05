#include "play/session/PlayParts.hpp"

#include <InventoryAdapter.hpp>

#include <functional>
#include <memory>
#include <optional>
#include <utility>

#include "Composition.hpp"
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
#include "field/FieldFeature.hpp"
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
#include "save/machine/SaveMachine.hpp"
#include "save_indicator.hpp"
#include "session_start.hpp"
#include "shop/shops/ShopHaggleScreen.hpp"
#include "shop/shops/ShopScreen.hpp"
#include "shop_job/job/ShopJobRulesPanel.hpp"
#include "shop_job_bar.hpp"
#include "sleep/sleep/SleepScreen.hpp"
#include "story/scenes/StoryFieldLink.hpp"
#include "story/scenes/StorySceneGlue.hpp"
#include "story/text/StoryTextbox.hpp"
#include "tournament/bracket/TournamentScheduleScreen.hpp"
#include "tournament/medals/AwardScreen.hpp"
#include "tournament_bracket_screen.hpp"
#include "world_map_screen.hpp"

namespace dwe::app {

PlayCore::PlayCore(const PlayContext& playContext, GameStart started,
                   std::unique_ptr<FieldFeature> field)
    : context(playContext), game(std::move(started)), scene(std::move(field)),
      species(*playContext.files, *game.session),
      modeOptions(modeOf(playContext.modes, *game.session), playContext.ui),
      composition(*playContext.composition) {}

PlayScenes::PlayScenes(PlayCore& core)
    : freeExploration({.ui = core.context.ui,
                       .scene = core.scene.get(),
                       .settings = core.context.userSettings,
                       .settingsFile = core.context.settingsFile},
                      startFreeExploration(
                          core.context.options->explore,
                          core.modeOptions.over(*core.context.userSettings).app.freeExploration)),
      battleGround(*core.scene),
      battleScreen({.session = core.game.session.get(),
                    .battle = core.game.systems.battle,
                    .inventory = core.game.systems.inventory,
                    .fieldItems = core.game.systems.fieldItems,
                    .ground = &battleGround,
                    .scene = core.scene.get(),
                    .species = core.species.table(),
                    .files = core.context.files,
                    .ui = core.context.ui,
                    .events = &core.context.composition->modules().events}),
      storyScenes(&core.context.composition->modules().events),
      feedScene(*core.game.session, *core.game.systems.inventory, *core.game.systems.fieldItems,
                *core.scene),
      fieldToilet(*core.game.session, *core.game.systems.fieldItems, *core.scene),
      fieldPoop(*core.game.session, *core.game.systems.poop, *core.scene), storyProps(*core.scene),
      bossArrival(*core.scene, &core.context.composition->modules().events) {}

PlayHud::PlayHud(PlayCore& core, PlayScenes& scenes, std::function<void()> guardFactsChanged)
    : partnerMenu({.session = core.game.session.get(),
                   .inventory = core.game.systems.inventory,
                   .species = core.species.table(),
                   .ui = core.context.ui,
                   .battle = core.game.systems.battle,
                   .story = core.game.systems.story,
                   .cards = core.game.systems.cards,
                   .city = core.game.systems.city,
                   .evolution = core.game.systems.evolution,
                   .feed = &scenes.feedScene}),
      partnerMenuRoutes({.menu = partnerMenu,
                         .battleBag = core.context.composition->battleBag(),
                         .changed = std::move(guardFactsChanged)}),
      chartRequirements(*core.context.ui, core.game.systems.evolution),
      fieldHud(*core.context.ui, *core.game.session),
      shopJobBar(core.game.systems.scenes != nullptr ? core.game.systems.scenes->rules().shopJob
                                                     : std::nullopt) {}

PlayStory::PlayStory(PlayCore& core)
    : sleepScreen(*core.game.session, *core.context.ui, core.scene->field().rules().transition),
      saveMachine({.session = core.game.session.get(),
                   .ui = core.context.ui,
                   .battle = core.game.systems.battle,
                   .registry = core.game.systems.registry,
                   .species = core.species.table(),
                   .city = core.game.systems.city,
                   .maps = core.scene->queries().mapTable(),
                   .scenes = core.game.systems.scenes,
                   .events = &core.context.composition->modules().events}),
      evolutionScene({.session = core.game.session.get(),
                      .scene = core.scene.get(),
                      .species = core.species.table(),
                      .evolution = core.game.systems.evolution,
                      .frameSeconds = core.scene->field().rules().transition.frameSeconds,
                      .fishing = core.game.systems.fishing}),
      deathScene({.session = core.game.session.get(),
                  .scene = core.scene.get(),
                  .story = core.game.systems.story,
                  .scenes = core.game.systems.scenes,
                  .transition = core.scene->field().rules().transition,
                  .ui = core.context.ui,
                  .species = core.species.table(),
                  .fishing = core.game.systems.fishing,
                  .events = &core.context.composition->modules().events}),
      endingScene({.session = core.game.session.get(),
                   .scene = core.scene.get(),
                   .species = core.species.table(),
                   .frameSeconds = core.scene->field().rules().transition.frameSeconds,
                   .events = &core.context.composition->modules().events}),
      eggBoxScreen(*core.game.session, *core.context.ui) {}

PlayMenus::PlayMenus(PlayCore& core)
    : shopJobRules({.ui = core.context.ui,
                    .job = core.game.systems.shopJob,
                    .scenes = core.game.systems.scenes,
                    .items = core.game.systems.inventory != nullptr
                                 ? &core.game.systems.inventory->items()
                                 : nullptr}),
      shopHaggleScreen({.ui = core.context.ui,
                        .job = core.game.systems.shopJob,
                        .story = core.game.systems.story,
                        .species = core.species.table(),
                        .items = core.game.systems.inventory != nullptr
                                     ? &core.game.systems.inventory->items()
                                     : nullptr,
                        .rules = &shopJobRules,
                        .tournament = core.game.systems.tournament}),
      gymScreen({.session = core.game.session.get(),
                 .story = core.game.systems.story,
                 .inventory = core.game.systems.inventory,
                 .battle = core.game.systems.battle,
                 .species = core.species.table(),
                 .scene = core.scene.get(),
                 .ui = core.context.ui}),
      shopScreen({.session = core.game.session.get(),
                  .shop = core.game.systems.shop,
                  .ui = core.context.ui,
                  .inventory = core.game.systems.inventory}),
      devMenu(*core.context.ui),
      itemKeeperScreen({.keeper = core.game.systems.itemKeeper, .ui = core.context.ui}),
      discardScreen({.menu = core.game.systems.discardMenu,
                     .inventory = core.game.systems.inventory,
                     .ui = core.context.ui}),
      jukeboxScreen({.jukebox = core.game.systems.jukebox,
                     .session = core.game.session.get(),
                     .species = core.species.table(),
                     .ui = core.context.ui}) {}

PlayVenues::PlayVenues(PlayCore& core)
    : scheduleScreen({.tournament = core.game.systems.tournament,
                      .session = core.game.session.get(),
                      .story = core.game.systems.story,
                      .species = core.species.table(),
                      .ui = core.context.ui}),
      bracketScreen({.tournament = core.game.systems.tournament,
                     .session = core.game.session.get(),
                     .species = core.species.table(),
                     .ui = core.context.ui}),
      matchScreen(core.context.ui), tradeScreen({.trader = core.game.systems.itemTrader,
                                                 .session = core.game.session.get(),
                                                 .sound = core.game.session->sound(),
                                                 .ui = core.context.ui}),
      bulkTrades({.trades = tradeScreen,
                  .systems = core.game.systems,
                  .ui = *core.context.ui,
                  .settings = *core.context.userSettings,
                  .settingsFile = core.context.settingsFile}),
      worldMapScreen({.ui = core.context.ui, .files = core.context.files}),
      cardShopScreen({.shop = core.game.systems.cardShop, .ui = core.context.ui}),
      meritShopScreen({.shop = core.game.systems.meritShop,
                       .session = core.game.session.get(),
                       .ui = core.context.ui}),
      moneyBoxScreen({.shop = core.game.systems.shop, .ui = core.context.ui}) {}

PlayField::PlayField(PlayCore& core)
    : fieldItemsScreen(*core.game.systems.fieldItems, *core.game.systems.inventory,
                       *core.context.ui, core.game.session->sound()),
      awardScreen(core.game.systems.medals, *core.game.session, *core.context.ui,
                  core.game.session->sound()),
      praiseScold(*core.game.session, *core.context.ui),
      fishingScreen(*core.game.systems.fishing, *core.game.systems.inventory, *core.game.session,
                    *core.context.ui, core.game.session->sound(), core.game.systems.story),
      curlingScreen(*core.game.systems.curling, *core.game.session, *core.context.ui,
                    core.game.session->sound(), &core.context.composition->modules().events) {}

PlayParts::PlayParts(const PlayContext& context, GameStart game,
                     std::unique_ptr<FieldFeature> scene)
    : core(context, std::move(game), std::move(scene)), scenes(core),
      hud(core, scenes, [this] { flags.guardFactsChanged = true; }), story(core), menus(core),
      venues(core), field(core) {}

PlayParts::~PlayParts() = default;

} // namespace dwe::app
