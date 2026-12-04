#include <CommandId.hpp>
#include <FeatureLifecycle.hpp>
#include <dwe/session/bird_transport.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/game_systems.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <vector>

#include "Composition.hpp"
#include "SessionLifecycle.hpp"
#include "adapter_fixture.hpp"
#include "commands/ToolCommands.hpp"
#include "coop/trades/TradeScreen.hpp"
#include "core/settings/DisplayApply.hpp"
#include "core/ui/ScreenRoutes.hpp"
#include "dev/tools/DevMenuScreen.hpp"
#include "discard_screen.hpp"
#include "egg_box_screen.hpp"
#include "feed_scene.hpp"
#include "field_items_screen.hpp"
#include "field_poop.hpp"
#include "field_toilet.hpp"
#include "fishing/fishing/FishingScreen.hpp"
#include "flow/TitleController.hpp"
#include "free_exploration.hpp"
#include "inventory/field_items/ItemKeeperScreen.hpp"
#include "jukebox/music/JukeboxScreen.hpp"
#include "partner/PartnerMenuController.hpp"
#include "pause_menu_ui.hpp"
#include "play/PlayRoutes.hpp"
#include "play_session.hpp"
#include "praise_scold_call.hpp"
#include "save_machine.hpp"
#include "shop/shops/CardShopScreen.hpp"
#include "shop/shops/MeritShopScreen.hpp"
#include "shop/shops/ShopHaggleScreen.hpp"
#include "shop/shops/ShopScreen.hpp"
#include "shop_job/job/ShopJobRulesPanel.hpp"
#include "sleep_screen.hpp"
#include "tournament/medals/AwardScreen.hpp"
#include "tournament_schedule_screen.hpp"

namespace dwe::app {
namespace {

// The pending list: the commands the game's handle() chains still take (the play session's, the
// title's and the app flow's). Phase A1 moves each into the route table of a feature and takes it
// off this list; a name here that has a route fails the test below, so it only shrinks, and it is
// empty when A1 ends.
constexpr auto ChainCommands = std::to_array<std::string_view>({
    "battle_bag_close",
    "battle_bag_open",
    "battle_charge",
    "battle_close",
    "battle_command",
    "battle_end_count",
    "battle_end_counted",
    "battle_throw",
    "coop_battle_cheer",
    "coop_battle_close",
    "coop_battle_item",
    "coop_battle_order",
    "coop_battle_target",
    "coop_close",
    "coop_connect",
    "coop_duel_answer",
    "coop_duel_cancel",
    "coop_duel_challenge",
    "coop_host",
    "coop_join",
    "coop_open",
    "coop_ready",
    "coop_start",
    "coop_trade_add",
    "coop_trade_answer",
    "coop_trade_cancel",
    "coop_trade_confirm",
    "coop_trade_take",
    "online_close",
    "online_code",
    "online_coop_roam",
    "online_dismiss",
    "online_field",
    "online_filter",
    "online_join",
    "online_join_code",
    "online_leave",
    "online_mode",
    "online_open",
    "online_open_to_join",
    "online_profile_icon",
    "online_profile_name",
    "online_profile_relay",
    "online_profile_save",
    "online_quick",
    "online_refresh",
    "online_retry",
    "online_sample",
    "versus",
    "versus_action",
});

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
  TradeScreen trade{{}};
  CardShopScreen cardShop{{}};
  MeritShopScreen meritShop{{}};
  AwardScreen award;
  FishingScreen fishing;

  SessionScreens(ui::Ui& ui, session::GameSession& session, session::GameSystems& systems)
      : award(nullptr, session, ui, nullptr),
        fishing(*systems.fishing, *systems.inventory, session, ui, nullptr, nullptr) {}

  core::Result<void> addRoutes(routing::CommandRouter& router) {
    return addScreenRoutes(router, shopJobRules, shopHaggle, shop, itemKeeper, jukebox,
                           trade, cardShop, meritShop, award, fishing);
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
  const auto composition = Composition::create({.ui = *menu.ui});
  REQUIRE(composition != nullptr);
  composition->session().start({.session = *session});
  CHECK(composition->modules().report.disabled("bird_transport"));
  features::bird_transport::BirdTransportPort& bird = composition->session().birdTransport();
  bird.open({.waits = true, .carrierSpecies = {}, .maps = nullptr});
  CHECK_FALSE(bird.active());
  CHECK_FALSE(composition->router().route({.name = "bird_action", .value = std::string{"up"}}));
  MenuShown menuShown;
  composition->shared().menu.targets().add(menuShown, MenuButtonOrder::Display);
  CHECK(composition->router().route({.name = "open_menu", .value = {}}));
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
  const auto composition = Composition::create({.ui = *menu.ui});
  composition->session().start({.session = *session, .birdTransport = &transport});
  REQUIRE(composition->modules().report.notes().empty());
  session::GameSystems systems = session::createGameSystems(packs.files());
  REQUIRE(systems.fishing != nullptr);
  REQUIRE(systems.inventory != nullptr);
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
  markRoutes<std::type_identity<DevMenuScreen>>(routes);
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

TEST_CASE("the app's composition outlives each game: a game's routes come and go with it") {
  const test::MenuUi menu;
  const session::testing::TestPacks packs;
  const auto composition = Composition::create({.ui = *menu.ui});
  const ui::UiCommand birdAction{.name = "bird_action", .value = std::string{"up"}};
  const auto birdActionId = static_cast<std::size_t>(*contract::commandIdOf("bird_action"));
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
