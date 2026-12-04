// A guest's battle bag: the ally its items fly to, the bag over the HUD and its throws.

#include <dwe/screens/bag_view.hpp>

#include <doctest/doctest.h>

#include "GuestBattleSide.hpp"
#include "GuestBattleUi.hpp"
#include "coop/battles/GuestBattleCommands.hpp"
#include "routes/RouteRun.hpp"

using namespace dwe::app::test::guest_battle;

TEST_CASE("a guest picks the partner its items fly to, and its throw names it to the host") {
  const auto species = speciesTable();
  const NameKeys names{&species, nullptr, &battle_test::testCatalog()};
  Battle battle = allyBattle(BattleSystemId::Classic);
  const FighterId ally = battle.state().allies.front().id;
  GuestSide guest;
  guest.begin(beginOf(battle));
  const coop::BattleBegin& begin = *guest.mirror.running();
  const coop::BattleRole role = *guest.mirror.role();
  REQUIRE(role == coop::BattleRole::Ally);

  // Its own partner first (none picked), then the host's, around both ways.
  const std::optional<std::size_t> host =
      dwe::app::coopNextThrowTarget(begin, role, Guest, std::nullopt, 1);
  CHECK(host == std::optional<std::size_t>{dwe::game::battle::PartnerId});
  CHECK_FALSE(dwe::app::coopNextThrowTarget(begin, role, Guest, host, 1).has_value());
  CHECK(dwe::app::coopNextThrowTarget(begin, role, Guest, std::nullopt, -1) == host);

  BattleView seen = guest.see(battle, ally, names, host);
  REQUIRE(seen.allies.size() == 1);
  CHECK(seen.allies.front().throwTarget);
  seen = guest.see(battle, ally, names);
  CHECK_FALSE(seen.allies.front().throwTarget);
  const dwe::screens::ScreenSettings settings =
      dwe::screens::settingsOf(guest.see(battle, ally, names, host));
  CHECK(std::ranges::any_of(settings, [](const dwe::screens::ScreenSetting& setting) {
    const auto* on = std::get_if<bool>(&setting.value);
    return setting.name == "battle.ally.0.throw_target" && on != nullptr && *on;
  }));

  const auto thrown = guest.mirror.action(coop::BattleActionKind::ThrowItem,
                                          static_cast<std::int32_t>(*host) + 1, "meat");
  REQUIRE(thrown);
  REQUIRE(guest.room.guest(Guest).send(coop::Message{*thrown}));
  guest.room.pump();
  const auto taken = receiveOf<coop::BattleAction>(guest.room.host(Guest));
  REQUIRE(taken);
  CHECK(taken->value == static_cast<std::int32_t>(dwe::game::battle::PartnerId) + 1);
}

TEST_CASE("a guest's bag opens over its battle HUD with the focus, as the host's does") {
  const auto species = speciesTable();
  const NameKeys names{&species, nullptr, &battle_test::testCatalog()};
  Battle battle = allyBattle(BattleSystemId::Classic);
  const FighterId ally = battle.state().allies.front().id;
  GuestSide guest;
  guest.begin(beginOf(battle));
  BattleUi screen;
  BattleView hud = guest.see(battle, ally, names);
  screen.showHud(hud);
  screen.frames(3);
  REQUIRE_FALSE(screen.ui->focusedElementId(dwe::app::BattleDocument).empty());

  hud.bagOpen = true;
  dwe::app::showCoopHudBag(*screen.ui, bagOfMeat(2), hud);
  // PartnerMenu::update publishes the open bag again in the same tick.
  dwe::screens::publish(*screen.ui, bagOfMeat(3), dwe::screens::BagRevisionSetting);
  screen.frames(3);
  for (int step = 0; step < 6; ++step) {
    battle.step();
  }
  BattleView later = guest.see(battle, ally, names);
  later.bagOpen = true;
  screen.showHud(later);
  screen.frames(10);
  CHECK(screen.ui->isVisible(dwe::app::PartnerMenuDocument));
  CHECK(screen.ui->focusedElementId(dwe::app::BattleDocument).empty());
  CHECK_FALSE(screen.ui->focusedElementId(dwe::app::PartnerMenuDocument).empty());
  CHECK(std::get<bool>(screen.ui->setting(dwe::screens::BagOpenSetting)));
  CHECK(screen.ui->elementShown(dwe::app::PartnerMenuDocument, "throw-hint"));
  CHECK_FALSE(screen.ui->elementHasClass(dwe::app::BattleDocument, "ally-0", "throw-target"));
  BattleView picked = guest.see(battle, ally, names, dwe::game::battle::PartnerId);
  picked.bagOpen = true;
  screen.showHud(picked);
  screen.frames(2);
  CHECK(screen.ui->elementHasClass(dwe::app::BattleDocument, "ally-0", "throw-target"));
}

TEST_CASE("the ally a guest picked to throw to goes dark once its battle bag closes") {
  const auto species = speciesTable();
  const NameKeys names{&species, nullptr, &battle_test::testCatalog()};
  Battle battle = allyBattle(BattleSystemId::Classic);
  const FighterId ally = battle.state().allies.front().id;
  GuestSide guest;
  guest.begin(beginOf(battle));
  BattleUi screen;
  dwe::app::CoopThrowPick target;
  target.pick(dwe::game::battle::PartnerId);
  BattleView picked = guest.see(battle, ally, names, target.lit());
  picked.bagOpen = true;
  screen.showHud(picked);
  dwe::app::showCoopHudBag(*screen.ui, bagOfMeat(2), picked);
  screen.frames(3);
  REQUIRE(screen.ui->elementHasClass(dwe::app::BattleDocument, "ally-0", "throw-target"));
  REQUIRE(std::get<bool>(screen.ui->setting(dwe::app::BagThrowPickSetting)));

  dwe::app::closeCoopHudBag(*screen.ui, target);
  CHECK_FALSE(target.lit().has_value());
  screen.showHud(guest.see(battle, ally, names, target.lit()));
  screen.frames(3);
  CHECK_FALSE(screen.ui->isVisible(dwe::app::PartnerMenuDocument));
  CHECK_FALSE(std::get<bool>(screen.ui->setting(dwe::app::BagThrowPickSetting)));
  CHECK_FALSE(screen.ui->elementHasClass(dwe::app::BattleDocument, "ally-0", "throw-target"));
}

TEST_CASE("a guest's item used after its bag closed still flies to the ally it picked") {
  const auto species = speciesTable();
  const NameKeys names{&species, nullptr, &battle_test::testCatalog()};
  Battle battle = allyBattle(BattleSystemId::Classic);
  GuestSide guest;
  guest.begin(beginOf(battle));
  BattleUi screen;
  dwe::app::CoopThrowPick target;
  const std::optional<std::size_t> host = dwe::app::coopNextThrowTarget(
      *guest.mirror.running(), *guest.mirror.role(), Guest, target.lit(), 1);
  REQUIRE(host == std::optional<std::size_t>{dwe::game::battle::PartnerId});
  target.pick(host);

  // partner_menu/slots.lua closes the bag and only then sends its Use.
  dwe::app::closeCoopHudBag(*screen.ui, target);
  CHECK_FALSE(target.lit().has_value());
  const auto thrown = guest.mirror.action(coop::BattleActionKind::ThrowItem, target.take(), "meat");
  REQUIRE(thrown);
  REQUIRE(guest.room.guest(Guest).send(coop::Message{*thrown}));
  guest.room.pump();
  const auto taken = receiveOf<coop::BattleAction>(guest.room.host(Guest));
  REQUIRE(taken);
  CHECK(taken->value == static_cast<std::int32_t>(dwe::game::battle::PartnerId) + 1);

  // The pick went with that throw: the next one flies to the guest's own partner.
  CHECK(target.take() == 0);
  target.pick(host);
  dwe::app::closeCoopHudBag(*screen.ui, target);
  target.reset();
  CHECK(target.take() == 0);
}

TEST_CASE("the host's battle closes a guest's field bag, never the bag of its battle HUD") {
  BattleUi screen;
  screen.ui->setSetting(dwe::app::PartnerMenuContextSetting, std::string{});
  screen.ui->show(dwe::app::PartnerMenuDocument, true);
  dwe::app::closeFieldBag(*screen.ui);
  CHECK_FALSE(screen.ui->isVisible(dwe::app::PartnerMenuDocument));

  screen.ui->setSetting(dwe::app::PartnerMenuContextSetting,
                        std::string{dwe::app::PartnerMenuBattleContext});
  screen.ui->show(dwe::app::PartnerMenuDocument, true);
  dwe::app::closeFieldBag(*screen.ui);
  CHECK(screen.ui->isVisible(dwe::app::PartnerMenuDocument));
}

TEST_CASE("the Use of a guest's battle bag is a throw, even when its bag has already closed") {
  CHECK(dwe::app::coopHudThrownSlot(2.0) == std::optional<std::size_t>{2});
  CHECK(dwe::app::coopHudThrownSlot(0.0) == std::optional<std::size_t>{0});
  CHECK_FALSE(dwe::app::coopHudThrownSlot({}).has_value());
  using dwe::contract::CommandId;
  using Commands = dwe::app::GuestBattleCommands;
  CHECK(dwe::app::routeHas<Commands>(CommandId::BagUse));
  CHECK(dwe::app::routeHas<Commands>(CommandId::BattleThrow));
  CHECK_FALSE(dwe::app::routeHas<Commands>(CommandId::BagDrop));
}
