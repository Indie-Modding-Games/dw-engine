#include <BattleAdapter.hpp>
#include <DigimonTable.hpp>
#include <PartnerEvents.hpp>
#include <PartnerMoves.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "BattleAdapterRig.hpp"

using dwe::assets::DigimonRow;
using dwe::game::partner::EventKind;
using dwe::session::PartnerMoves;
using dwe::session::testing::madeUpRow;
using dwe::session::testing::TestPacks;
using dwe::session::testing::battle_rig::BattleRigAdapters;
using dwe::session::testing::battle_rig::sessionWithBattle;
using dwe::session::testing::battle_rig::ShotPosition;
using dwe::session::testing::battle_rig::victory;

TEST_CASE("a reborn partner equips one move again and keeps the learned ones") {
  const TestPacks packs;
  BattleRigAdapters adapters;
  auto session = sessionWithBattle(packs, adapters);
  REQUIRE(adapters.battle->finish(*session, victory()).has_value());
  adapters.battle->routePartnerEvent(*session, {.kind = EventKind::Reborn, .value = 0});
  const PartnerMoves& moves = adapters.battle->moveBook().moves();
  CHECK(moves.equipped.at(0) == 0);
  CHECK_FALSE(moves.equipped.at(dwe::game::battle::FinisherSlot).has_value());
  CHECK(dwe::session::knows(moves, "dynamite_kick"));
}

TEST_CASE("script_common.c lostAllLives: (10 - trainer level) * 2 percent of the moves, rounded") {
  // Trainer level 1, 20 moves: 18 % of 20 is 3.6, rounded to 4.
  CHECK(dwe::session::movesToForget(20, 1) == 4);
  // 18 % of 2 is 0.36: none.
  CHECK(dwe::session::movesToForget(2, 1) == 0);
  // 18 % of 3 is 0.54: one.
  CHECK(dwe::session::movesToForget(3, 1) == 1);
  CHECK(dwe::session::movesToForget(30, 10) == 0);
  CHECK(dwe::session::movesToForget(0, 0) == 0);
}

TEST_CASE("utils2.c unlearnMove: the partner forgets only that move and its place empties") {
  const TestPacks packs;
  BattleRigAdapters adapters;
  auto session = sessionWithBattle(packs, adapters);
  REQUIRE(adapters.battle->finish(*session, victory()).has_value());
  REQUIRE(adapters.battle->moveBook().learnMoveNumber(1).has_value());
  REQUIRE(adapters.battle->moveBook().learnMoveNumber(22).has_value());
  REQUIRE(adapters.battle->moveBook().equip(*session, 1, ShotPosition).has_value());
  const std::vector<std::int32_t> known = adapters.battle->moveBook().knownMoveNumbers();
  CHECK(std::ranges::contains(known, 1));
  CHECK(std::ranges::contains(known, 22));
  CHECK(std::ranges::contains(known, 46));
  const std::vector<std::string> forgotten =
      adapters.battle->moveBook().unlearnMoveNumber(*session, 1);
  // The original's 16-bit mask also cleared aqua_magic (22), in the word's upper half.
  CHECK(forgotten == std::vector<std::string>{"shot"});
  CHECK(dwe::session::knows(adapters.battle->moveBook().moves(), "aqua_magic"));
  const PartnerMoves& moves = adapters.battle->moveBook().moves();
  CHECK_FALSE(moves.equipped.at(1).has_value());
  CHECK(dwe::session::knows(moves, "dynamite_kick"));
  CHECK_FALSE(dwe::session::knows(moves, "shot"));
}

TEST_CASE("an evolution teaches the new form's move and sets the four places again") {
  // evl.c: EVL_applyEvolution: learnMove, then moves[0..3]; the result's fourth place (the
  // finisher) enters the fifth slot (BattleCombatant.hpp).
  using dwe::session::MoveSlot;
  const TestPacks packs;
  BattleRigAdapters adapters;
  auto session = sessionWithBattle(packs, adapters);
  const std::array<std::optional<dwe::session::MoveSlot>, dwe::game::evolution::EquippedMoveSlots>
      equipped{2, std::nullopt, std::nullopt, 5};
  adapters.battle->moveBook().evolveMoves(std::string{"dynamite_kick"}, equipped);
  const PartnerMoves& moves = adapters.battle->moveBook().moves();
  CHECK(dwe::session::knows(moves, "dynamite_kick"));
  CHECK(dwe::session::knows(moves, "punch"));
  CHECK(moves.equipped.at(0) == MoveSlot{2});
  CHECK(moves.equipped.at(dwe::game::battle::FinisherSlot) == MoveSlot{5});

  // A form that learns nothing (an in-training one) only has its places set.
  const std::vector<std::string> learned = moves.learned;
  adapters.battle->moveBook().evolveMoves(std::nullopt, {});
  CHECK(adapters.battle->moveBook().moves().learned == learned);
  CHECK_FALSE(adapters.battle->moveBook().moves().equipped.at(0).has_value());
}

TEST_CASE("confirming a technique clears its slot when equipped, else takes the first free one") {
  // game_menu.c: getEquippedSlot and equipMove. Measured in the original (2026-11-04,
  // 03_partner_status): the equipped technique cleared, then back in slot 0; an unknown one changed
  // nothing.
  using dwe::session::MoveSlot;
  using dwe::session::PartnerMoves;
  using dwe::session::TechniqueToggle;
  using dwe::session::toggleTechnique;
  const auto& catalog = battle_test::testCatalog();
  const DigimonRow species =
      madeUpRow("made_up", 3, {"punch", "shot", "poison_bite", "dizzy_ray", "stun_slap"});
  PartnerMoves moves;
  moves.learned = {"dizzy_ray", "poison_bite", "punch", "shot", "stun_slap"};
  const auto equipped = [&](std::size_t place) { return moves.equipped.at(place); };

  CHECK(toggleTechnique(moves, species, catalog, 0) == TechniqueToggle::Equipped);
  CHECK(equipped(0) == MoveSlot{0});
  CHECK(toggleTechnique(moves, species, catalog, 0) == TechniqueToggle::Removed);
  CHECK_FALSE(equipped(0).has_value());
  // Not learned, or no move in the species' slot: nothing changes.
  CHECK(toggleTechnique(moves, species, catalog, 7) == TechniqueToggle::Unavailable);
  CHECK(moves.equipped == PartnerMoves{}.equipped);

  // The four techniques' places take the four learned ones; with every one taken, a further
  // technique refuses (Full).
  for (const MoveSlot slot : {1, 2, 3, 0}) {
    CHECK(toggleTechnique(moves, species, catalog, slot) == TechniqueToggle::Equipped);
  }
  CHECK(toggleTechnique(moves, species, catalog, 4) == TechniqueToggle::Full);
  // A cleared slot in the middle is the first free one.
  CHECK(toggleTechnique(moves, species, catalog, 2) == TechniqueToggle::Removed);
  CHECK(toggleTechnique(moves, species, catalog, 2) == TechniqueToggle::Equipped);
  CHECK(equipped(1) == MoveSlot{2});
  CHECK(equipped(3) == MoveSlot{0});
}
