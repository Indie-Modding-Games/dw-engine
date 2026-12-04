#pragma once

// A guest's side of a battle over a real link (coop-combat.md §7.1): the host's battle, the
// guest's mirror of it and what the guest's HUD reads from it.

#include <dwe/assets/digimon_table.hpp>
#include <dwe/game/coop/battle.hpp>
#include <dwe/game/coop/protocol.hpp>
#include <dwe/screens/battle_view.hpp>
#include <dwe/screens/name_keys.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "coop/battle_view/CoopBattleView.hpp"
#include "packages/game/battle/tests/fixture.hpp"
#include "packages/game/coop/tests/support/coop_room.hpp"

namespace dwe::app::test::guest_battle {

namespace coop = dwe::game::coop;
using dwe::game::battle::Battle;
using dwe::game::battle::BattleSetup;
using dwe::game::battle::BattleSystemId;
using dwe::game::battle::FighterId;
using dwe::screens::BattleView;
using dwe::screens::NameKeys;

constexpr coop::PlayerId Guest = 1;

inline dwe::assets::DigimonTable speciesTable() {
  dwe::assets::DigimonTable table;
  for (const auto& [id, index] :
       std::vector<std::pair<std::string, std::int32_t>>{{"hero", 3}, {"foe", 12}, {"buddy", 5}}) {
    dwe::assets::DigimonRow row;
    row.id = id;
    row.index = index;
    table.digimon.push_back(row);
  }
  return table;
}

// An ally of `owner`'s by its tamer, its discipline halfway.
inline dwe::game::battle::AllySetup coopAlly(dwe::game::battle::Combatant partner,
                                             coop::PlayerId owner) {
  dwe::game::battle::PartnerCondition condition;
  condition.discipline = 50;
  return {.partner = std::move(partner),
          .condition = std::move(condition),
          .tamer = {.x = 300, .z = -800},
          .owner = owner,
          .startStance = dwe::game::battle::Stance::Aggressive};
}

inline Battle allyBattle(BattleSystemId system) {
  using namespace battle_test;
  BattleSetup setup =
      duel(evenStats(900, 100), evenStats(700, 80), {"punch", "shot", "", "big_finish"});
  setup.system = system;
  setup.allies.push_back(
      coopAlly(fighterWith("buddy", evenStats(800, 300), {"punch", "shot", "", "big_finish"},
                           {.x = 300, .z = 0}),
               Guest));
  return startBattle(std::move(setup), 9);
}

inline coop::BattleBegin beginOf(const Battle& battle) {
  std::vector<std::string> species;
  for (const auto& fighter : battle.state().fighters) {
    species.push_back(fighter.combatant.species);
  }
  return {.battle = 1,
          .starter = coop::HostPlayerId,
          .ask = 0,
          .mapId = "m",
          .enemyNpcs = {5},
          .species = std::move(species),
          .fixedFight = false,
          .allies = {Guest},
          .folder = battle.system() == BattleSystemId::Folder,
          .moves = dwe::app::coopBattleMovesOf(battle)};
}

template <typename T>
std::optional<T> receiveOf(coop::CoopLink& link) {
  while (auto message = link.receive()) {
    if (auto* found = std::get_if<T>(&*message)) {
      return std::move(*found);
    }
  }
  return std::nullopt;
}

struct GuestSide {
  coop::test::CoopRoom room{{.guests = 1}};
  coop::BattleMirror mirror{Guest};
  std::uint32_t frames = 0;

  GuestSide() { REQUIRE(room.connect()); }

  // This guest's action as the host's room takes it.
  std::optional<coop::BattleAction> toHost(const std::optional<coop::BattleAction>& action) {
    REQUIRE(action);
    REQUIRE(room.guest(Guest).send(coop::Message{*action}));
    room.pump();
    return receiveOf<coop::BattleAction>(room.host(Guest));
  }

  void begin(const coop::BattleBegin& begin) {
    REQUIRE(room.host(Guest).send(coop::Message{begin}));
    room.pump();
    const auto received = receiveOf<coop::BattleBegin>(room.guest(Guest));
    REQUIRE(received);
    mirror.receive(*received);
  }

  BattleView see(const Battle& battle, FighterId own, const NameKeys& names,
                 std::optional<std::size_t> throwTarget = std::nullopt,
                 const std::function<void(coop::BattleFrame&)>& edit = {}) {
    coop::BattleFrame frame = dwe::app::coopBattleFrameOf(battle, own);
    if (edit) {
      edit(frame);
    }
    frame.battle = mirror.running()->battle;
    frame.frame = ++frames;
    frame.phase = coop::BattlePhase::Fight;
    REQUIRE(room.host(Guest).send(coop::Message{frame}));
    room.pump();
    const auto received = receiveOf<coop::BattleFrame>(room.guest(Guest));
    REQUIRE(received);
    mirror.receive(*received);
    REQUIRE(mirror.frame());
    return dwe::app::coopBattleViewOf({.begin = &*mirror.running(),
                                       .frame = &*mirror.frame(),
                                       .fighters = mirror.frame()->fighters,
                                       .role = *mirror.role(),
                                       .self = Guest,
                                       .partner = nullptr,
                                       .moves = nullptr,
                                       .bagOpen = false,
                                       .throwTarget = throwTarget},
                                      names);
  }
};

// A battle of the system with the guest's ally, the names its views take and the guest's side,
// which begins on it when the test says. It stays where it is made: the names point at the table.
struct AllyFight {
  dwe::assets::DigimonTable species = speciesTable();
  NameKeys names{&species, nullptr, &battle_test::testCatalog()};
  Battle battle;
  FighterId ally;
  GuestSide guest;

  explicit AllyFight(BattleSystemId system = BattleSystemId::Classic)
      : battle{allyBattle(system)}, ally{battle.state().allies.front().id} {}
};

// The menu as the guest sees it and as the host does, row by row.
inline void checkSameMenu(const BattleView& guest, const BattleView& host) {
  REQUIRE(guest.menu.size() == host.menu.size());
  for (std::size_t index = 0; index < host.menu.size(); ++index) {
    CAPTURE(index);
    CHECK(guest.menu[index].labelKey == host.menu[index].labelKey);
  }
}

// Each fighter as the guest sees it and as the host does, by what `field` reads of it.
template <typename Field>
void checkSameFighters(const BattleView& guest, const BattleView& host, Field field) {
  REQUIRE(guest.fighters.size() == host.fighters.size());
  for (std::size_t index = 0; index < host.fighters.size(); ++index) {
    CAPTURE(index);
    CHECK(field(guest.fighters[index]) == field(host.fighters[index]));
  }
}

inline void checkSameOrders(const BattleView& guest, const BattleView& host) {
  REQUIRE(guest.allies.size() == host.allies.size());
  for (std::size_t row = 0; row < host.allies.size(); ++row) {
    CHECK(guest.allies[row].orderKey == host.allies[row].orderKey);
  }
}

inline void checkSameGauge(const BattleView& guest, const BattleView& host) {
  CHECK(host.finisher.goal > 0);
  CHECK(guest.finisher.progress == host.finisher.progress);
  CHECK(guest.finisher.goal == host.finisher.goal);
  CHECK(guest.finisher.ready == host.finisher.ready);
}

} // namespace dwe::app::test::guest_battle
