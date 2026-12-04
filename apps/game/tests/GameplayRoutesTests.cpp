#include <CommandId.hpp>
#include <CommandRouter.hpp>
#include <dwe/ui/ui.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Composition.hpp"
#include "battle/BattleFightCommands.hpp"
#include "flow/PlayFlow.hpp"
#include "partner/PartnerMenuController.hpp"
#include "partner/menu/PartnerMenu.hpp"
#include "pause_menu_ui.hpp"
#include "play/session/PlaySession.hpp"
#include "routes/GameplayRoutes.hpp"

namespace dwe::app {
namespace {

using contract::CommandId;

class FakePort final : public CommandPort {
public:
  [[nodiscard]] bool takes(CommandId /*id*/) const override { return open; }
  void act(CommandId id, const ui::UiValue& value) override {
    acted.push_back(std::string{contract::commandName(id)});
    last = value;
  }

  bool open = true;
  std::vector<std::string> acted;
  ui::UiValue last;
};

class FakeBag final : public BattleBagPort {
public:
  [[nodiscard]] bool takesBagUse() const override { return true; }
  void useInBattle(const ui::UiValue& /*value*/) override { ++uses; }

  int uses = 0;
};

ui::UiCommand commandNamed(std::string_view name, ui::UiValue value = {}) {
  return ui::UiCommand{.name = std::string{name}, .value = std::move(value)};
}

std::string_view ownerOf(const routing::CommandRouter& router, CommandId id) {
  return router.handlerOf(static_cast<std::size_t>(std::to_underlying(id)));
}

core::Result<std::unique_ptr<PlaySession>> noGame(const PlayStart& /*start*/) {
  return core::fail("no game in this test");
}

} // namespace

TEST_CASE("the co-op, online, versus and battle commands each have their controller's route") {
  routing::CommandRouter router{contract::CommandNames};
  GameplayRoutes routes;
  REQUIRE(routes.addTo(router).has_value());
  CHECK(ownerOf(router, CommandId::CoopHost) == "coop_lobby");
  CHECK(ownerOf(router, CommandId::OnlineProfileSave) == "online_rooms");
  CHECK(ownerOf(router, CommandId::CoopTradeTake) == "coop_play");
  CHECK(ownerOf(router, CommandId::CoopDuelAnswer) == "coop_play");
  CHECK(ownerOf(router, CommandId::VersusAction) == "versus");
  CHECK(ownerOf(router, CommandId::BattleEndCounted) == "battle");
  CHECK(ownerOf(router, CommandId::BagUse).empty());
}

TEST_CASE(
    "without their parts the gameplay routes take nothing and the bag use stays the field's") {
  routing::CommandRouter router{contract::CommandNames};
  GameplayRoutes routes;
  REQUIRE(routes.addTo(router).has_value());
  for (const std::string_view name :
       {"coop_open", "online_open", "coop_battle_order", "versus", "battle_command"}) {
    CHECK_FALSE(router.route(commandNamed(name)));
  }
  CHECK_FALSE(routes.battleBag().takesBagUse());
}

TEST_CASE("a bound part gets its commands with their values while it takes them") {
  routing::CommandRouter router{contract::CommandNames};
  GameplayRoutes routes;
  REQUIRE(routes.addTo(router).has_value());
  FakePort lobby;
  FakePort play;
  FakeBag bag;
  routes.bind({.coopLobby = &lobby, .coopPlay = &play, .battleBag = &bag});
  CHECK(router.route(commandNamed("coop_host", true)));
  CHECK(lobby.acted == std::vector<std::string>{"coop_host"});
  CHECK(std::get<bool>(lobby.last));
  play.open = false;
  CHECK_FALSE(router.route(commandNamed("coop_trade_add", std::string{"meat"})));
  CHECK(play.acted.empty());
  CHECK_FALSE(router.route(commandNamed("online_open")));
  CHECK(routes.battleBag().takesBagUse());
  routes.battleBag().useInBattle(2.0);
  CHECK(bag.uses == 1);
  routes.bind({});
  CHECK_FALSE(router.route(commandNamed("coop_host")));
  CHECK_FALSE(routes.battleBag().takesBagUse());
}

TEST_CASE("the watched co-op battle takes the battle's commands before the play's own") {
  FakePort play;
  FakePort watched;
  BattleFightCommands battle{play, &watched};
  CHECK(battle.takes(CommandId::BattleCharge));
  battle.act(CommandId::BattleCharge, {});
  CHECK(watched.acted == std::vector<std::string>{"battle_charge"});
  CHECK(play.acted.empty());
  watched.open = false;
  battle.act(CommandId::BattleCharge, {});
  CHECK(play.acted == std::vector<std::string>{"battle_charge"});
  play.open = false;
  CHECK_FALSE(battle.takes(CommandId::BattleCharge));
  CHECK_FALSE(battle.takesBagUse());
}

TEST_CASE("without a game the play's battle takes nothing, not even a bag use") {
  PlayFlow flow{noGame};
  const auto battle = BattleFightCommands::create(flow, nullptr);
  CHECK_FALSE(battle->takes(CommandId::BattleCommand));
  CHECK_FALSE(battle->takesBagUse());
}

TEST_CASE(
    "a bag use in a battle reaches the battle on screen through the composition, not the bag") {
  const test::MenuUi ui;
  const auto composition = Composition::create({.ui = *ui.ui});
  FakePort play;
  FakePort watched;
  BattleFightCommands battle{play, &watched};
  composition->gameplay().bind({.battle = &battle, .battleBag = &battle});
  PartnerMenu menu{{}};
  int fieldUses = 0;
  PartnerMenuController controller{{.menu = menu,
                                    .battleBag = composition->battleBag(),
                                    .changed = [&fieldUses] { ++fieldUses; }}};
  routing::CommandRouter router{contract::CommandNames};
  REQUIRE(router.add(controller).has_value());

  // The guest's watched HUD takes the use as a throw.
  CHECK(router.route(commandNamed("bag_use", 2.0)));
  CHECK(watched.acted == std::vector<std::string>{"bag_use"});
  CHECK(play.acted.empty());
  // The host's own battle screen takes it while its fight runs.
  watched.open = false;
  CHECK(router.route(commandNamed("bag_use", 1.0)));
  CHECK(play.acted == std::vector<std::string>{"bag_use"});
  CHECK(std::get<double>(play.last) == 1.0);
  CHECK(fieldUses == 0);
  // Out of battle it is the field bag's.
  play.open = false;
  CHECK(router.route(commandNamed("bag_use", std::string{"not a slot"})));
  CHECK(fieldUses == 1);
  composition->gameplay().bind({});
}

} // namespace dwe::app
