#include <BirdTransport.hpp>
#include <CommandId.hpp>
#include <FeatureLifecycle.hpp>
#include <GameSession.hpp>
#include <GameSystems.hpp>
#include <OptionId.hpp>
#include <ShopJobRulesPanel.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "Composition.hpp"
#include "SessionLifecycle.hpp"
#include "adapter_fixture.hpp"
#include "card_duel/CardDuelHub.hpp"
#include "card_duel/CardSoundPlayer.hpp"
#include "card_market/CardMarketScreen.hpp"
#include "care/feeding/EggBoxScreen.hpp"
#include "care/feeding/FeedScene.hpp"
#include "care/field/FieldPoop.hpp"
#include "care/field/FieldToilet.hpp"
#include "commands/ToolCommands.hpp"
#include "controls/ControlsController.hpp"
#include "coop/trades/TradeScreen.hpp"
#include "core/settings/CardFiguresOptions.hpp"
#include "core/settings/CardMotionOptions.hpp"
#include "core/settings/DisplayApply.hpp"
#include "core/settings/MapLayersOptions.hpp"
#include "core/settings/NeedBubbleOptions.hpp"
#include "core/settings/NotebookStyleOptions.hpp"
#include "core/settings/SettingsApply.hpp"
#include "core/settings/StyleOptions.hpp"
#include "core/settings/UserConfig.hpp"
#include "core/skins/UiAddonSetting.hpp"
#include "core/ui/ScreenRoutes.hpp"
#include "dev/tools/DevMenuScreen.hpp"
#include "dev/tools/FreeExploration.hpp"
#include "fishing/fishing/FishingScreen.hpp"
#include "flow/TitleController.hpp"
#include "flow/title/TitleOptions.hpp"
#include "inventory/bag/DiscardScreen.hpp"
#include "inventory/field_items/FieldItemsScreen.hpp"
#include "inventory/field_items/ItemKeeperScreen.hpp"
#include "jukebox/music/JukeboxScreen.hpp"
#include "notebook/NotebookPage.hpp"
#include "partner/PartnerMenuController.hpp"
#include "partner/field/PraiseScoldCall.hpp"
#include "pause_menu_ui.hpp"
#include "play/PlayRoutes.hpp"
#include "play/session/PlaySession.hpp"
#include "play/session/PlaySettingRoutes.hpp"
#include "save/machine/SaveMachine.hpp"
#include "shop/shops/CardShopScreen.hpp"
#include "shop/shops/MeritShopScreen.hpp"
#include "shop/shops/ShopHaggleScreen.hpp"
#include "shop/shops/ShopScreen.hpp"
#include "sleep/sleep/SleepScreen.hpp"
#include "touch_hud/TouchOptions.hpp"
#include "tournament/bracket/TournamentScheduleScreen.hpp"
#include "tournament/medals/AwardScreen.hpp"

namespace dwe::app {
namespace {

// The pending list: the commands the game's handle() chains still take. Phase A1 moved each into
// the route table of a feature and emptied it; a name added here that has a route fails the test
// below.
constexpr std::array<std::string_view, 0> ChainCommands{};

// The options no controller takes on purpose, in a game or with none: none so far.
constexpr std::array<std::string_view, 0> UnroutedOptions{};

// The option controllers of the whole run; the title's toggles join them while no game runs and
// the game's settings while one does.
using RunOptionTypes =
    std::tuple<std::type_identity<SceneOptions>, std::type_identity<SoundOptions>,
               std::type_identity<GameRuleOptions>, std::type_identity<BattleRewardOptions>,
               std::type_identity<CoopOptions>, std::type_identity<NeedBubbleOptions>,
               std::type_identity<CardMotionOptions>, std::type_identity<CardFiguresOptions>,
               std::type_identity<StyleOptions>, std::type_identity<MapLayersOptions>,
               std::type_identity<NotebookStyleOptions>, std::type_identity<UiToggleOptions>,
               std::type_identity<DisplayOptions>, std::type_identity<UiAddonChanger>,
               std::type_identity<TouchOptions>>;

class CountedFeature final : public modules::FeatureLifecycle {
public:
  core::Result<void> onNewGame() override {
    ++newGames;
    return {};
  }
  core::Result<void> onLoad() override {
    ++loads;
    return {};
  }

  int newGames = 0;
  int loads = 0;
};

// The play's controllers as empty tags, to read their route tables without a game.
template <class... C>
std::tuple<std::type_identity<C>...> tagsOf(std::tuple<C...>* /*types*/) {
  return {};
}
using PlayControllerTypes = decltype(tagsOf(static_cast<PlayControllers*>(nullptr)));

template <class Row>
void markRoute(std::vector<std::vector<std::string_view>>& routes, std::string_view owner) {
  if constexpr (Row::Kind == routing::RouteKind::Handler) {
    routes.at(Row::Command).push_back(owner);
  }
}

template <class Tag>
void markRoutes(std::vector<std::vector<std::string_view>>& routes) {
  using C = typename Tag::type;
  std::apply(
      [&routes](const auto&... route) {
        (markRoute<std::remove_cvref_t<decltype(route)>>(routes, C::Name), ...);
      },
      C::routes());
}

// The rows of a controller's route table, read from its type alone.
template <class Tag>
void markTableRoutes(std::vector<std::vector<std::string_view>>& routes) {
  using C = typename Tag::type;
  using Table = decltype(C::routes());
  [&routes]<std::size_t... Row>(std::index_sequence<Row...>) {
    (markRoute<std::tuple_element_t<Row, Table>>(routes, C::Name), ...);
  }(std::make_index_sequence<std::tuple_size_v<Table>>{});
}

// The display's side of the menu button: the menu shows once no feature held it.
class MenuShown final : public MenuButtonTarget {
public:
  bool pressMenu() override {
    ++presses;
    return true;
  }

  int presses = 0;
};

// The play session's menu screens, whose routes it adds to the composition's router.
struct SessionScreens {
  ShopJobRulesPanel shopJobRules{{}};
  ShopHaggleScreen shopHaggle{{}};
  ShopScreen shop{{}};
  ItemKeeperScreen itemKeeper{{}};
  JukeboxScreen jukebox{{}};
  NotebookPage notebook{{}};
  TradeScreen trade{{}};
  CardShopScreen cardShop{{}};
  CardMarketScreen cardMarket{{}};
  MeritShopScreen meritShop{{}};
  AwardScreen award;
  FishingScreen fishing;

  SessionScreens(ui::Ui& ui, session::GameSession& session, session::GameSystems& systems)
      : award(nullptr, session, ui, nullptr),
        fishing(*systems.raising.fishing, *systems.raising.inventory, session, ui, nullptr,
                nullptr) {}

  core::Result<void> addRoutes(routing::CommandRouter& router) {
    return addScreenRoutes(router, shopJobRules, shopHaggle, shop, itemKeeper, jukebox, notebook,
                           trade, cardShop, cardMarket, meritShop, award, fishing);
  }
};

bool chained(std::string_view name) {
  return std::ranges::find(ChainCommands, name) != ChainCommands.end();
}

} // namespace

TEST_CASE("the game composes with every optional feature left out, each on its null object") {
  const test::MenuUi menu;
  const session::testing::TestPacks packs;
  const auto session = session::testing::newGameWith(packs, {});
  modules::LoadReport report;
  const auto composition = Composition::create({.ui = *menu.ui, .report = report});
  REQUIRE(composition != nullptr);
  composition->session().start({.session = *session});
  CHECK(composition->modules().report.disabled("bird_transport"));
  features::bird_transport::BirdTransportPort& bird = composition->session().birdTransport();
  bird.open({.waits = true, .carrierSpecies = {}, .maps = nullptr});
  CHECK_FALSE(bird.active());
  CHECK_FALSE(composition->router().route(
      {.name = std::string{contract::commandName(contract::CommandId::BirdAction)},
       .value = std::string{"up"}}));
  MenuShown menuShown;
  composition->shared().menu.targets().add(menuShown, MenuButtonOrder::Display);
  CHECK(composition->router().route(
      {.name = std::string{contract::commandName(contract::CommandId::OpenMenu)}, .value = {}}));
  CHECK(menuShown.presses == 1);
  composition->shared().menu.targets().remove(menuShown);
  composition->modules().scheduler.tick();
  composition->modules().scheduler.present();
  CHECK(composition->modules().scheduler.newGame().has_value());
}

TEST_CASE("every command of the UI contract has one handler: a route or the chain") {
  const test::MenuUi menu;
  const session::testing::TestPacks packs;
  const auto session = session::testing::newGameWith(packs, {});
  session::BirdTransport transport{{}};
  modules::LoadReport report;
  const auto composition = Composition::create({.ui = *menu.ui, .report = report});
  composition->session().start({.session = *session, .birdTransport = &transport});
  REQUIRE(composition->modules().report.notes().empty());
  session::GameSystems systems = session::createGameSystems(packs.files());
  REQUIRE(systems.raising.fishing != nullptr);
  REQUIRE(systems.raising.inventory != nullptr);
  SessionScreens screens{*menu.ui, *session, systems};
  REQUIRE(screens.addRoutes(composition->router()).has_value());
  const routing::CommandRouter& router = composition->router();
  std::vector<std::vector<std::string_view>> routes(contract::CommandNames.size());
  for (std::size_t command = 0; command < routes.size(); ++command) {
    if (const std::string_view owner = router.handlerOf(command); !owner.empty()) {
      routes.at(command).push_back(owner);
    }
  }
  std::apply([&routes](auto... controller) { (markRoutes<decltype(controller)>(routes), ...); },
             PlayControllerTypes{});
  markRoutes<std::type_identity<TitleController>>(routes);
  markRoutes<std::type_identity<DisplayApply>>(routes);
  markRoutes<std::type_identity<DsPanelController>>(routes);
  markRoutes<std::type_identity<DevMenuLineController>>(routes);
  markRoutes<std::type_identity<UiAddonReloadController>>(routes);
  markRoutes<std::type_identity<TouchLayoutController>>(routes);
  markRoutes<std::type_identity<ControlsController>>(routes);
  markRoutes<std::type_identity<TamerLookController>>(routes);
  markRoutes<std::type_identity<DevMenuScreen>>(routes);
  markRoutes<std::type_identity<CardDuelHub>>(routes);
  markRoutes<std::type_identity<CardSoundPlayer>>(routes);
  for (std::size_t command = 0; command < routes.size(); ++command) {
    const std::string_view name = contract::CommandNames.at(command);
    const std::size_t handlers = routes.at(command).size() + std::size_t{chained(name)};
    std::string owners;
    for (const std::string_view owner : routes.at(command)) {
      owners += std::format(" {}", owner);
    }
    CHECK_MESSAGE(handlers == 1, std::format("{} has {} handlers: the routes of{} and the chain {}",
                                             name, handlers, owners, chained(name)));
  }
  for (const std::string_view name : ChainCommands) {
    CHECK_MESSAGE(contract::commandIdOf(name).has_value(),
                  std::format("{} is no command of contract.yaml", name));
  }
}

TEST_CASE("every option of the UI contract has one handler, in a game and with none") {
  for (const bool inGame : {false, true}) {
    CAPTURE(inGame);
    std::vector<std::vector<std::string_view>> routes(contract::OptionNames.size());
    std::apply(
        [&routes](auto... controller) { (markTableRoutes<decltype(controller)>(routes), ...); },
        RunOptionTypes{});
    if (inGame) {
      markTableRoutes<std::type_identity<PlaySettingRoutes>>(routes);
    } else {
      markTableRoutes<std::type_identity<TitleToggleOptions>>(routes);
    }
    for (std::size_t option = 0; option < routes.size(); ++option) {
      const std::string_view name = contract::OptionNames.at(option);
      const std::size_t expected = std::ranges::contains(UnroutedOptions, name) ? 0 : 1;
      std::string owners;
      for (const std::string_view owner : routes.at(option)) {
        owners += std::format(" {}", owner);
      }
      CHECK_MESSAGE(routes.at(option).size() == expected,
                    std::format("{} has {} handlers:{}", name, routes.at(option).size(), owners));
    }
  }
}

TEST_CASE("the title's toggles leave the option router while a game runs and come back after") {
  const test::MenuUi menu;
  const session::testing::TestPacks packs;
  modules::LoadReport report;
  const auto composition = Composition::create({.ui = *menu.ui, .report = report});
  UserConfig config;
  TitleToggleOptions toggles{*menu.ui, config};
  REQUIRE(composition->session().addIdleOptions(toggles));
  const auto worldMap = static_cast<std::size_t>(contract::OptionId::WorldMap);
  CHECK(composition->options().handlerOf(worldMap) == TitleToggleOptions::Name);
  for (int game = 0; game < 2; ++game) {
    const auto session = session::testing::newGameWith(packs, {});
    composition->session().start({.session = *session});
    CHECK(composition->options().handlerOf(worldMap).empty());
    CHECK(composition->options().dispatch({.name = "world_map", .value = false}) ==
          routing::RouteOutcome::Unrouted);
    composition->session().end();
    CHECK(composition->options().handlerOf(worldMap) == TitleToggleOptions::Name);
  }
  CHECK(composition->options().route({.name = "world_map", .value = false}));
  CHECK(config.settings.hud.worldMap == std::optional<bool>{false});
}

TEST_CASE("the app's composition outlives each game: a game's routes come and go with it") {
  const test::MenuUi menu;
  const session::testing::TestPacks packs;
  modules::LoadReport report;
  const auto composition = Composition::create({.ui = *menu.ui, .report = report});
  const ui::UiCommand birdAction{
      .name = std::string{contract::commandName(contract::CommandId::BirdAction)},
      .value = std::string{"up"}};
  const auto birdActionId = static_cast<std::size_t>(contract::CommandId::BirdAction);
  CHECK_FALSE(composition->router().route(birdAction));
  for (int game = 0; game < 2; ++game) {
    const auto session = session::testing::newGameWith(packs, {});
    session::BirdTransport transport{{}};
    composition->session().start({.session = *session, .birdTransport = &transport});
    CHECK_FALSE(composition->router().handlerOf(birdActionId).empty());
    composition->session().end();
    CHECK_FALSE(composition->session().birdTransport().active());
    CHECK(composition->router().handlerOf(birdActionId).empty());
  }
  CHECK(composition->modules().report.notes().empty());
}

TEST_CASE("the session's new game and loaded save reach the features in the scheduler") {
  const session::testing::TestPacks packs;
  const auto session = session::testing::newGameWith(packs, {});
  modules::EventBus events;
  modules::TickScheduler scheduler{events};
  CountedFeature feature;
  scheduler.add(feature);
  SessionLifecycle lifecycle{scheduler};
  REQUIRE(lifecycle.startNewGame(*session).has_value());
  lifecycle.afterLoad(*session);
  CHECK(feature.newGames == 1);
  CHECK(feature.loads == 1);
}

} // namespace dwe::app
