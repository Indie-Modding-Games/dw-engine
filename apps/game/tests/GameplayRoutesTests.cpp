#include <CommandId.hpp>
#include <CommandRouter.hpp>
#include <Ui.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Composition.hpp"
#include "battle/BattleController.hpp"
#include "battle/PlayBattleOrders.hpp"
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
    acted.push_back(id);
    last = value;
  }

  bool open = true;
  std::vector<CommandId> acted;
  ui::UiValue last;
};

// The play's battle screen: records the orders it gets.
class FakeOrders final : public BattleOrderPort {
public:
  [[nodiscard]] bool ready() const override { return open; }
  [[nodiscard]] bool fighting() const override { return open; }
  void command(const ui::UiValue& number) override { take(CommandId::BattleCommand, number); }
  void charge() override { take(CommandId::BattleCharge, {}); }
  void openBag() override { take(CommandId::BattleBagOpen, {}); }
  void closeBag() override { take(CommandId::BattleBagClose, {}); }
  void throwItem(const ui::UiValue& slot) override { take(CommandId::BattleThrow, slot); }
  void useBag(const ui::UiValue& slot) override { take(CommandId::BagUse, slot); }
  void close() override { take(CommandId::BattleClose, {}); }
  void endCount() override { take(CommandId::BattleEndCount, {}); }
  void endCounted() override { take(CommandId::BattleEndCounted, {}); }

  bool open = true;
  std::vector<CommandId> acted;
  ui::UiValue last;

private:
  void take(CommandId id, const ui::UiValue& value) {
    acted.push_back(id);
    last = value;
  }
};

ui::UiCommand routeSent(CommandId id, ui::UiValue value = {}) {
  return ui::UiCommand{.name = std::string{contract::commandName(id)}, .value = std::move(value)};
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
  for (const CommandId id : {CommandId::CoopOpen, CommandId::OnlineOpen, CommandId::CoopBattleOrder,
                             CommandId::Versus, CommandId::BattleCommand}) {
    CHECK_FALSE(router.route(routeSent(id)));
  }
  CHECK_FALSE(routes.battleBag().takesBagUse());
}

TEST_CASE("a bound part gets its commands with their values while it takes them") {
  routing::CommandRouter router{contract::CommandNames};
  GameplayRoutes routes;
  REQUIRE(routes.addTo(router).has_value());
  FakePort lobby;
  FakePort play;
  routes.bind({.coopLobby = &lobby, .coopPlay = &play});
  CHECK(router.route(routeSent(CommandId::CoopHost, true)));
  CHECK(lobby.acted == std::vector<CommandId>{CommandId::CoopHost});
  CHECK(std::get<bool>(lobby.last));
  play.open = false;
  CHECK_FALSE(router.route(routeSent(CommandId::CoopTradeAdd, std::string{"meat"})));
  CHECK(play.acted.empty());
  CHECK_FALSE(router.route(routeSent(CommandId::OnlineOpen)));
  routes.bind({});
  CHECK_FALSE(router.route(routeSent(CommandId::CoopHost)));
}

TEST_CASE("the watched co-op battle takes the battle's commands before the play's own") {
  routing::CommandRouter router{contract::CommandNames};
  BattleController battle;
  REQUIRE(router.add(battle).has_value());
  FakeOrders own;
  FakePort watched;
  battle.bind(&own, &watched);
  CHECK(router.route(routeSent(CommandId::BattleCharge)));
  CHECK(watched.acted == std::vector<CommandId>{CommandId::BattleCharge});
  CHECK(own.acted.empty());
  watched.open = false;
  CHECK(router.route(routeSent(CommandId::BattleThrow, 2.0)));
  CHECK(router.route(routeSent(CommandId::BattleEndCounted)));
  CHECK(own.acted == std::vector<CommandId>{CommandId::BattleThrow, CommandId::BattleEndCounted});
  own.open = false;
  CHECK_FALSE(router.route(routeSent(CommandId::BattleCharge)));
  CHECK_FALSE(battle.takesBagUse());
}

TEST_CASE("without a game the play's battle takes nothing, not even a bag use") {
  PlayFlow flow{noGame};
  const PlayBattleOrders orders{flow};
  CHECK_FALSE(orders.ready());
  CHECK_FALSE(orders.fighting());
}

TEST_CASE(
    "a bag use in a battle reaches the battle on screen through the composition, not the bag") {
  const test::MenuUi ui;
  modules::LoadReport report;
  const auto composition = Composition::create({.ui = *ui.ui, .report = report});
  auto own = std::make_unique<FakeOrders>();
  FakeOrders& play = *own;
  FakePort watched;
  composition->gameplay().bindBattle(std::move(own), &watched);
  PartnerMenu menu{{}};
  int fieldUses = 0;
  PartnerMenuController controller{{.menu = menu,
                                    .battleBag = composition->battleBag(),
                                    .changed = [&fieldUses] { ++fieldUses; }}};
  routing::CommandRouter router{contract::CommandNames};
  REQUIRE(router.add(controller).has_value());

  // The guest's watched HUD takes the use as a throw.
  CHECK(router.route(routeSent(CommandId::BagUse, 2.0)));
  CHECK(watched.acted == std::vector<CommandId>{CommandId::BagUse});
  CHECK(play.acted.empty());
  // The host's own battle screen takes it while its fight runs.
  watched.open = false;
  CHECK(router.route(routeSent(CommandId::BagUse, 1.0)));
  CHECK(play.acted == std::vector<CommandId>{CommandId::BagUse});
  CHECK(std::get<double>(play.last) == 1.0);
  CHECK(fieldUses == 0);
  // Out of battle it is the field bag's.
  play.open = false;
  CHECK(router.route(routeSent(CommandId::BagUse, std::string{"not a slot"})));
  CHECK(fieldUses == 1);
  composition->gameplay().bindBattle(nullptr, nullptr);
}

} // namespace dwe::app
