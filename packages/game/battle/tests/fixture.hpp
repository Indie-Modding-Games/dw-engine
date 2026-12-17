#pragma once

// Shared helpers of the battle tests: the original battle section from the game pack, a small
// made-up moves table with the moves the section names, and fighters to put in a battle.

#include <Battle.hpp>
#include <CoreYaml.hpp>
#include <FileSystem.hpp>
#include <MoveTable.hpp>
#include <Ruleset.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <format>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace battle_test {

using namespace dwe::game::battle;

template <typename T>
std::string errorOf(const dwe::core::Result<T>& result) {
  return result ? std::string{} : result.error().message;
}

inline std::string originalSectionText() {
  const auto bytes = dwe::assets::DiskFileSystem{}.readFile(std::filesystem::path{DWE_GAME_PACK} /
                                                            "rules" / "original" / "battle.yaml");
  REQUIRE(bytes);
  return {reinterpret_cast<const char*>(bytes->data()), bytes->size()};
}

inline dwe::ruleset::Section sectionOf(std::string_view yaml) {
  auto node = dwe::core::parseYaml(yaml);
  REQUIRE_MESSAGE(node, errorOf(node));
  return {.name = std::string{SectionName},
          .owner = "test",
          .file = "rules/test/battle.yaml",
          .node = *node};
}

// The original section with one line replaced: `from` must be in it.
inline std::string originalWith(std::string_view from, std::string_view to) {
  std::string text = originalSectionText();
  const auto at = text.find(from);
  REQUIRE(at != std::string::npos);
  text.replace(at, from.size(), to);
  return text;
}

inline BattleRules rulesOf(std::string_view yaml) {
  auto rules = readBattleRules(sectionOf(yaml));
  REQUIRE_MESSAGE(rules, errorOf(rules));
  return std::move(*rules);
}

inline const BattleRules& originalRules() {
  static const BattleRules rules = rulesOf(originalSectionText());
  return rules;
}

// A made-up move: numbers chosen for the tests, not the original's.
inline dwe::assets::MoveEntry testMove(std::string id, std::int32_t index, std::int32_t range,
                                       std::int32_t power, std::int32_t mpCost,
                                       std::int32_t distance, std::int32_t special,
                                       std::int32_t status = 0, std::int32_t statusChance = 0,
                                       std::int32_t flags = 1) {
  dwe::assets::MoveEntry entry;
  entry.id = std::move(id);
  entry.index = index;
  entry.name = entry.id;
  entry.distance = distance;
  entry.power = power;
  entry.mpCost = mpCost;
  entry.iframes = 6;
  entry.range = range;
  entry.special = special;
  entry.status = status;
  entry.accuracy = 100;
  entry.statusChance = statusChance;
  entry.flags = flags;
  return entry;
}

constexpr std::int32_t Melee = 1;
constexpr std::int32_t Ranged = 2;
constexpr std::int32_t Area = 3;
constexpr std::int32_t Self = 4;
constexpr std::int32_t Near = 250000;

inline dwe::assets::MoveTable testMoveTable() {
  std::vector<dwe::assets::MoveEntry> moves = {
      testMove("punch", 0, Melee, 30, 5, 0, 1),
      testMove("shot", 1, Ranged, 40, 10, Near, 0),
      testMove("poison_bite", 2, Melee, 20, 5, 0, 3, 1, 100),
      testMove("dizzy_ray", 3, Ranged, 20, 5, Near, 2, 2, 100),
      testMove("stun_slap", 4, Melee, 20, 5, 0, 1, 3, 100),
      testMove("squash", 5, Melee, 20, 5, 0, 6, 4, 100),
      testMove("wide_blast", 6, Area, 35, 20, Near, 4),
      testMove("aqua_magic", 22, Self, 0, 10, 0, 0, 0, 0, 0),
      testMove("full_potential", 31, Self, 0, 10, 0, 0, 0, 0, 0),
      testMove("mass_morph", 35, Self, 0, 11, 0, 0, 0, 0, 0),
      testMove("muscle_charge", 40, Self, 0, 10, 0, 0, 0, 0, 0),
      testMove("war_cry", 43, Self, 0, 10, 0, 0, 0, 0, 0),
      // The ruleset names these moves by their ids, the numbered ones included (dynamite_kick_48,
      // horizontal_kick_57, move_121): the number in such an id names a move of the original, not
      // the made-up number here, which keeps the original's specialty block.
      testMove("dynamite_kick", 46, Melee, 50, 15, 0, 1),
      testMove("counter", 47, Melee, 40, 0, 0, 1),
      testMove("dynamite_kick_48", 42, Melee, 50, 15, 0, 1),
      testMove("horizontal_kick", 50, Melee, 45, 12, 0, 1),
      testMove("horizontal_kick_57", 51, Melee, 45, 12, 0, 1),
      testMove("big_finish", 60, Melee, 200, 0, 0, 1),
      testMove("move_121", 119, Ranged, 15, 0, Near, 0),
      // A move of the group that shares a cooldown (flag 2).
      testMove("group_blast", 7, Ranged, 35, 5, Near, 4, 0, 0, 3),
  };
  moves.at(12).learnChances = dwe::assets::LearnChances{100, 100, 100};
  // The other numbers of the finisher range the ruleset names, which the catalog checks are moves
  // of the original.
  for (std::int32_t index = 58; index <= 112; ++index) {
    if (std::ranges::none_of(
            moves, [&](const dwe::assets::MoveEntry& move) { return move.index == index; })) {
      moves.push_back(testMove(std::format("filler_{}", index), index, Self, 0, 0, 0, 0, 0, 0, 0));
    }
  }
  return dwe::assets::MoveTable{std::move(moves)};
}

inline const MoveCatalog& testCatalog() {
  static const MoveCatalog catalog = [] {
    auto built = MoveCatalog::build(testMoveTable(), originalRules());
    REQUIRE_MESSAGE(built, errorOf(built));
    return std::move(*built);
  }();
  return catalog;
}

inline CombatStats evenStats(std::int32_t hp, std::int32_t value) {
  return {.maxHp = hp,
          .maxMp = 500,
          .offense = value,
          .defense = value,
          .speed = value,
          .brain = value};
}

template <typename Species>
inline Combatant speciesFighter(const Species& species, const MoveCatalog& moves, Point at) {
  Combatant combatant = combatantOf(species);
  const std::int32_t value = 100 * std::max(species.level, 1);
  combatant.stats = evenStats(value * 3, value);
  combatant.stats.maxMp = 9999;
  combatant.hp = combatant.stats.maxHp;
  combatant.mp = combatant.stats.maxMp;
  std::size_t slot = 0;
  for (const std::optional<std::string>& move : combatant.speciesMoves) {
    if (slot == FinisherSlot) {
      break;
    }
    if (move) {
      const auto ref = moves.find(*move);
      if (ref.has_value() && moves.at(*ref).finisher == false && moves.at(*ref).counter == false) {
        combatant.moves.at(slot++) = *move;
      }
    }
  }
  combatant.movePriorities = {10, 10, 10, 0, 10};
  combatant.position = at;
  return combatant;
}

// A fighter with the given moves (empty strings leave a slot empty) at a point.
inline Combatant fighterWith(std::string species, CombatStats stats, std::vector<std::string> moves,
                             Point at) {
  Combatant combatant;
  combatant.species = std::move(species);
  combatant.level = 3;
  combatant.type = DigimonType::Vaccine;
  combatant.specials = {1, std::nullopt, std::nullopt};
  combatant.radius = 100;
  combatant.stats = stats;
  combatant.hp = stats.maxHp;
  combatant.mp = stats.maxMp;
  for (std::size_t slot = 0; slot < moves.size() && slot < EquippedSlots; ++slot) {
    if (!moves[slot].empty()) {
      combatant.moves.at(slot) = moves[slot];
    }
  }
  // The priorities keep the original's shape: the fourth technique's place is the addition and
  // starts at no weight, the finisher's stays the fifth's (BattleCombatant.hpp).
  combatant.movePriorities = {10, 10, 10, 0, 10};
  combatant.position = at;
  combatant.bits = 50;
  return combatant;
}

// A partner against one enemy, a short walk apart.
inline BattleSetup duel(CombatStats partner, CombatStats enemy,
                        std::vector<std::string> partnerMoves = {"punch"},
                        std::vector<std::string> enemyMoves = {"punch"}) {
  BattleSetup setup;
  setup.partner = fighterWith("hero", partner, std::move(partnerMoves), {.x = 0, .z = 0});
  setup.enemies.push_back(fighterWith("foe", enemy, std::move(enemyMoves), {.x = 0, .z = 600}));
  setup.condition.discipline = 50;
  setup.tamer = {.x = 0, .z = -800};
  return setup;
}

// A second partner with `stats` beside the first, its player `owner` behind it.
inline void addCoopAlly(BattleSetup& setup, CombatStats stats, std::uint8_t owner) {
  AllySetup& ally = setup.allies.emplace_back();
  ally.partner = fighterWith("buddy", stats, {"punch"}, {.x = 300, .z = 0});
  ally.condition = {
      .discipline = 50, .tiredness = 0, .sick = false, .injured = false, .knownMoves = {}};
  ally.tamer = {.x = 300, .z = -800};
  ally.owner = owner;
}

inline Battle startBattle(BattleSetup setup, std::uint64_t seed,
                          const BattleRules& rules = originalRules()) {
  auto battle = Battle::start(std::move(setup), rules, testCatalog(), originalStrategies(), seed);
  REQUIRE_MESSAGE(battle, errorOf(battle));
  return std::move(*battle);
}

// Steps until the battle ends or the frame limit; returns every event.
inline BattleEvents runToEnd(Battle& battle, std::int64_t limit = 20000) {
  BattleEvents all;
  while (!battle.finished() && battle.state().frame < limit) {
    const BattleEvents& frame = battle.step();
    all.insert(all.end(), frame.begin(), frame.end());
  }
  return all;
}

// The result of a finished battle; fails the test if it has none.
inline const BattleResult& resultOf(const Battle& battle) {
  static const BattleResult none;
  const std::optional<BattleResult>& result = battle.result();
  REQUIRE(result.has_value());
  return result ? *result : none;
}

// The reference of a move of a catalog; fails the test if it has none.
inline MoveRef refOf(const MoveCatalog& moves, std::string_view id) {
  const std::optional<MoveRef> found = moves.find(id);
  REQUIRE(found.has_value());
  return found.value_or(MoveRef{});
}

// A duel whose enemy shoots from 650 units away, as fast as the partner.
inline BattleSetup shootingDuel(std::vector<std::string> partnerMoves) {
  BattleSetup setup =
      duel(evenStats(400, 120), evenStats(400, 120), std::move(partnerMoves), {"shot"});
  setup.enemies.front().position = {.x = 0, .z = 650};
  return setup;
}

// The duel of the finisher's tests (seed 11), run until the partner's finisher gauge is full or
// for 5000 frames.
inline Battle finisherDuel() {
  Battle battle = startBattle(
      duel(evenStats(2000, 300), evenStats(2000, 100), {"punch", "", "", "", "big_finish"}), 11);
  while (battle.state().partner().finisherProgress < battle.state().partner().finisherGoal &&
         battle.state().frame < 5000) {
    battle.step();
  }
  return battle;
}

// Whether the enemy fought cautiously at any frame of the first `frames`.
inline bool enemyEverCautious(Battle& battle, std::int64_t frames) {
  bool cautious = false;
  while (!battle.finished() && battle.state().frame < frames) {
    battle.step();
    cautious = cautious || battle.state().fighters.at(1).chargeMode == ChargeMode::Cautious;
  }
  return cautious;
}

// Where the partner and the enemy of a duel stand.
inline std::vector<Point> duelPositions(const Battle& battle) {
  return {battle.state().fighters[0].position, battle.state().fighters[1].position};
}

inline bool hasEvent(const BattleEvents& events, dwe::game::battle::EventKind kind) {
  return std::ranges::any_of(events,
                             [kind](const BattleEvent& event) { return event.kind == kind; });
}

} // namespace battle_test
