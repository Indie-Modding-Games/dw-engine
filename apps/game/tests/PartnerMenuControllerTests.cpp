#include <CommandId.hpp>
#include <CommandRouter.hpp>
#include <OptionalPort.hpp>

#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "battle/BattleBagPort.hpp"
#include "partner/PartnerMenuController.hpp"
#include "partner/menu/PartnerMenu.hpp"

namespace dwe::app {
namespace {

class RecordedBattleBag final : public BattleBagPort {
public:
  [[nodiscard]] bool takesBagUse() const override { return inBattle; }
  void useInBattle(const ui::UiValue& value) override { uses.push_back(value); }

  bool inBattle = false;
  std::vector<ui::UiValue> uses;
};

} // namespace

TEST_CASE("bag_use goes to the battle when its port takes it, and to the field's bag otherwise") {
  RecordedBattleBag battle;
  const auto port = modules::OptionalPort<BattleBagPort>::of(&battle);
  PartnerMenu menu{{}};
  int changes = 0;
  PartnerMenuController controller{
      {.menu = menu, .battleBag = port, .changed = [&changes] { ++changes; }}};
  routing::CommandRouter router{contract::CommandNames};
  REQUIRE(router.add(controller).has_value());

  battle.inBattle = true;
  CHECK(router.route(
      {.name = std::string{contract::commandName(contract::CommandId::BagUse)}, .value = 2.0}));
  REQUIRE(battle.uses.size() == 1);
  CHECK(std::get<double>(battle.uses.front()) == 2.0);
  CHECK(changes == 0);

  battle.inBattle = false;
  CHECK(router.route({.name = std::string{contract::commandName(contract::CommandId::BagUse)},
                      .value = std::string{"not a slot"}}));
  CHECK(battle.uses.size() == 1);
  CHECK(changes == 1);
}

TEST_CASE("the partner menu's praise and scold play their scene in the field") {
  const modules::OptionalPort<BattleBagPort> none;
  PartnerMenu menu{{}};
  std::vector<bool> played;
  PartnerMenuController controller{
      {.menu = menu, .battleBag = none, .changed = {}, .gesture = [&played](bool scold) {
         played.push_back(scold);
         return true;
       }}};
  routing::CommandRouter router{contract::CommandNames};
  REQUIRE(router.add(controller).has_value());
  CHECK(router.route(
      {.name = std::string{commandName(contract::CommandId::PartnerScold)}, .value = {}}));
  CHECK(router.route(
      {.name = std::string{commandName(contract::CommandId::PartnerPraise)}, .value = {}}));
  CHECK(played == std::vector<bool>{true, false});
}

TEST_CASE("without battles every bag use is the field's") {
  const modules::OptionalPort<BattleBagPort> none;
  PartnerMenu menu{{}};
  int changes = 0;
  PartnerMenuController controller{
      {.menu = menu, .battleBag = none, .changed = [&changes] { ++changes; }}};
  routing::CommandRouter router{contract::CommandNames};
  REQUIRE(router.add(controller).has_value());
  CHECK(router.route({.name = std::string{contract::commandName(contract::CommandId::BagUse)},
                      .value = std::string{"not a slot"}}));
  CHECK(changes == 1);
}

} // namespace dwe::app
