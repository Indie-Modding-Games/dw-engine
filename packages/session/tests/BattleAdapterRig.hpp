#pragma once

#include <BattleAdapter.hpp>
#include <DigimonTable.hpp>
#include <EvolutionAdapter.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <PartnerState.hpp>
#include <SaveStorage.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "AdapterRig.hpp"
#include "adapter_fixture.hpp"
#include "packages/game/battle/tests/fixture.hpp"

// A new game with the battle adapter on made-up species and the battle tests' moves.
namespace dwe::session::testing::battle_rig {

// The made-up new game partner's move list: techniques at 0 to 3, a finisher at 4 and 6, and a gap.
inline constexpr std::int32_t FinisherPosition = 6;
inline constexpr std::int32_t ShotPosition = 1;
inline constexpr std::int32_t Bits = 120;
inline constexpr std::int32_t FullHp = 900;

inline assets::DigimonRow madeUpRow(std::string id, std::int32_t index,
                                    std::vector<std::string> moves) {
  assets::DigimonRow row;
  row.id = std::move(id);
  row.index = index;
  row.name = row.id;
  row.radius = 100;
  row.type = 2;
  row.level = 3;
  row.special = {1, std::nullopt, std::nullopt};
  for (std::size_t slot = 0; slot < moves.size(); ++slot) {
    if (!moves[slot].empty()) {
      row.moves.at(slot) = moves[slot];
    }
  }
  return row;
}

// The fixture forms' new game partner with made-up moves, and a foe.
inline assets::DigimonTable madeUpDigimon() {
  assets::DigimonTable table;
  table.digimon.push_back(madeUpRow("agum", 8,
                                    {"punch", "shot", "dynamite_kick", "war_cry", "big_finish", "",
                                     "big_finish", "", "poison_bite"}));
  table.digimon.push_back(madeUpRow("foe", 90, {"punch"}));
  // An enemy's copy of the partner's form: a model, the same name and no move of its own.
  assets::DigimonRow copy = madeUpRow("agum_copy", 91, {});
  copy.name = "agum";
  copy.boneCount = 20;
  table.digimon.push_back(copy);
  return table;
}

struct Adapters {
  BattleAdapter* battle = nullptr;
  InventoryAdapter* inventory = nullptr;
};

// The inventory and battle adapters, in that order, the inventory's evolution items going to
// `evolution`.
inline std::vector<std::unique_ptr<SessionSystem>>
battleSystems(const TestPacks& packs, Adapters& adapters, EvolutionAdapter* evolution) {
  auto inventory = fixtureInventory(packs, evolution);
  auto battle =
      std::make_unique<BattleAdapter>(BattleAdapterDesc{.files = &packs.files(),
                                                        .digimon = madeUpDigimon(),
                                                        .moves = battle_test::testMoveTable(),
                                                        .inventory = inventory.get()});
  adapters = {.battle = battle.get(), .inventory = inventory.get()};
  return systemsOf(std::move(inventory), std::move(battle));
}

inline std::unique_ptr<GameSession>
sessionWithBattle(const TestPacks& packs, Adapters& adapters,
                  game::save::MemorySaveStorage* storage = nullptr,
                  std::string_view rulesetId = "original") {
  return newGameWith(packs, battleSystems(packs, adapters, nullptr), storage, 7, rulesetId);
}

template <typename Change>
void changePartner(GameSession& session, Change change) {
  game::partner::PartnerState state = session.partner().state();
  change(state);
  REQUIRE(session.partner().restore(state).has_value());
}

inline game::battle::BattleResult victory() {
  game::battle::BattleResult result;
  result.outcome = game::battle::Outcome::Victory;
  result.partnerHp = 40;
  result.partnerMp = 30;
  result.statGains = {10, 0, 3, 0, 0, 2};
  result.bits = Bits;
  result.drops = {{.item = "tonic", .species = "foe", .position = {.x = 100, .z = 600}}};
  result.learnedMoves = {"dynamite_kick", "punch"};
  result.care = {.happiness = 2, .discipline = 0, .tiredness = 5, .battles = 1};
  result.foodChange = -15;
  result.elapsedMinutes = 20;
  return result;
}

inline BattleRequest duelWithFoe() {
  game::battle::Combatant foe =
      battle_test::fighterWith("foe", battle_test::evenStats(50, 1), {"punch"}, {.x = 0, .z = 600});
  return {.enemies = {std::move(foe)},
          .scripted = false,
          .tamerless = false,
          .map = "test_map",
          .tamer = {.x = 0, .z = -800},
          .partner = {.x = 0, .z = -600},
          .kind = game::battle::BattleKind::Normal,
          .timeLimit = std::nullopt,
          .recruitOnVictory = "foe",
          .matchMusic = std::nullopt,
          .predefined = false,
          .visitor = std::nullopt,
          .allies = {},
          .coopScaling = {},
          .duel = std::nullopt};
}

} // namespace dwe::session::testing::battle_rig
