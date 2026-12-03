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

#include "Composition.hpp"
#include "SessionLifecycle.hpp"
#include "adapter_fixture.hpp"
#include "coop/trades/TradeScreen.hpp"
#include "core/ui/ScreenRoutes.hpp"
#include "dev/tools/DevMenuScreen.hpp"
#include "fishing/fishing/FishingScreen.hpp"
#include "inventory/field_items/ItemKeeperScreen.hpp"
#include "jukebox/music/JukeboxScreen.hpp"
#include "pause_menu_ui.hpp"
#include "shop/shops/CardShopScreen.hpp"
#include "shop/shops/MeritShopScreen.hpp"
#include "shop/shops/ShopHaggleScreen.hpp"
#include "shop/shops/ShopScreen.hpp"
#include "shop_job/job/ShopJobRulesPanel.hpp"
#include "tournament/medals/AwardScreen.hpp"

namespace dwe::app {
namespace {

// The pending list: the commands the game's handle() chains still take (the play session's, the
// title's and the app flow's). Phase A1 moves each into the route table of a feature and takes it
// off this list; a name here that has a route fails the test below, so it only shrinks, and it is
// empty when A1 ends.
constexpr auto ChainCommands = std::to_array<std::string_view>({
    "bag_drop",
    "bag_move",
    "bag_sort",
    "bag_use",
    "battle_bag_close",
    "battle_bag_open",
    "battle_charge",
    "battle_close",
    "battle_command",
    "battle_end_count",
    "battle_end_counted",
    "battle_throw",
    "choose_destination",
    "choose_slot",
    "continue",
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
    "dev_menu_run",
    "dialog_answer",
    "discard_action",
    "ds_select",
    "egg_box_choose",
    "egg_box_closed",
    "egg_box_move",
    "erase",
    "field_item_notice_closed",
    "field_item_notice_ok",
    "naming_accept",
    "naming_erase",
    "naming_write",
    "new_game_mode",
    "new_game_mode_back",
    "new_game_randomizer",
    "new_game_rules",
    "new_game_rules_back",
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
    "open_dev_menu",
    "open_menu",
    "open_partner_menu",
    "partner_praise",
    "partner_scold",
    "partner_toggle_technique",
    "play",
    "play_without_saving",
    "praise",
    "quick_save",
    "quit",
    "save_machine_cancel",
    "save_machine_choose",
    "scold",
    "skin_picker_done",
    "sleep",
    "sleep_and_save",
    "sleep_only",
    "sleep_wake",
    "slots_back",
    "stay_here",
    "story_advance",
    "story_cancel",
    "story_choose",
    "title_landing",
    "title_options",
    "title_options_back",
    "title_skin_picker",
    "to_title",
    "tournament_schedule_action",
    "ui_addon_reload",
    "ui_skin_preview",
    "versus",
    "versus_action",
    "world_map_action",
    "world_map_go_to",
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

// The play session's menu screens, whose routes it adds to the composition's router.
struct SessionScreens {
  DevMenuScreen devMenu;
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
      : devMenu(ui), award(nullptr, session, ui, nullptr),
        fishing(*systems.fishing, *systems.inventory, session, ui, nullptr, nullptr) {}

  core::Result<void> addRoutes(routing::CommandRouter& router) {
    return addScreenRoutes(router, devMenu, shopJobRules, shopHaggle, shop, itemKeeper, jukebox,
                           trade, cardShop, meritShop, award, fishing);
  }
};

bool chained(std::string_view name) {
  return std::ranges::find(ChainCommands, name) != ChainCommands.end();
}

} // namespace

TEST_CASE("the game composes with every optional feature left out, each on its null object") {
  const test::MenuUi menu;
  const auto composition = Composition::create({.ui = *menu.ui});
  REQUIRE(composition != nullptr);
  CHECK(composition->modules().report.disabled("bird_transport"));
  features::bird_transport::BirdTransportPort& bird = composition->birdTransport();
  bird.open({.waits = true, .carrierSpecies = {}, .maps = nullptr});
  CHECK_FALSE(bird.active());
  CHECK_FALSE(composition->router().route({.name = "bird_action", .value = std::string{"up"}}));
  CHECK_FALSE(composition->router().route({.name = "open_menu", .value = {}}));
  composition->modules().scheduler.tick();
  composition->modules().scheduler.present();
  CHECK(composition->modules().scheduler.newGame().has_value());
}

TEST_CASE("every command of the UI contract has one handler: a route or the chain") {
  const test::MenuUi menu;
  const session::testing::TestPacks packs;
  const auto session = session::testing::newGameWith(packs, {});
  session::BirdTransport transport{{}};
  const auto composition =
      Composition::create({.ui = *menu.ui, .session = session.get(), .birdTransport = &transport});
  REQUIRE(composition->modules().report.notes().empty());
  session::GameSystems systems = session::createGameSystems(packs.files());
  REQUIRE(systems.fishing != nullptr);
  REQUIRE(systems.inventory != nullptr);
  SessionScreens screens{*menu.ui, *session, systems};
  REQUIRE(screens.addRoutes(composition->router()).has_value());
  const routing::CommandRouter& router = composition->router();
  for (std::size_t command = 0; command < contract::CommandNames.size(); ++command) {
    const std::string_view name = contract::CommandNames.at(command);
    const std::string_view route = router.handlerOf(command);
    CHECK_MESSAGE(route.empty() == chained(name),
                  std::format("{} has {} handlers: the route of {} and the chain {}", name,
                              int{!route.empty()} + int{chained(name)}, route, chained(name)));
  }
  for (const std::string_view name : ChainCommands) {
    CHECK_MESSAGE(contract::commandIdOf(name).has_value(),
                  std::format("{} is no command of contract.yaml", name));
  }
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
