#include <BattleAdapter.hpp>
#include <BattleRegistry.hpp>
#include <DigimonTable.hpp>
#include <PartnerMoves.hpp>
#include <SaveFile.hpp>
#include <SessionGameClear.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

#include "BattleAdapterRig.hpp"

using dwe::assets::DigimonRow;
using dwe::assets::DigimonTable;
using dwe::session::PartnerMoves;
using dwe::session::testing::errorOf;
using dwe::session::testing::TestPacks;
using dwe::session::testing::battle_rig::BattleRigAdapters;
using dwe::session::testing::battle_rig::madeUpDigimon;
using dwe::session::testing::battle_rig::sessionWithBattle;
using dwe::session::testing::battle_rig::victory;

namespace {

// The partner's moves in a new game that loaded `file`.
PartnerMoves movesLoadedFrom(const TestPacks& packs, const dwe::game::save::SaveFile& file) {
  BattleRigAdapters loading;
  const auto loaded = sessionWithBattle(packs, loading);
  const auto read = loaded->saves().loadFile(file);
  REQUIRE_MESSAGE(read.has_value(), errorOf(read));
  return loading.battle->moveBook().moves();
}

} // namespace

TEST_CASE("the ending's save finishes the game and gives the registry's last record") {
  // main_menu.c: gameClearSave (MAIN_STATE 2) and awardMachinedramonData: record 39 takes the
  // partner's name, stats and discipline as another species with three of its techniques.
  const TestPacks packs;
  BattleRigAdapters adapters;
  const auto session = sessionWithBattle(packs, adapters);
  dwe::session::BattleRegistry registry;
  const auto partner = dwe::session::registeredPartnerOf(*session, *adapters.battle);
  REQUIRE_MESSAGE(partner.has_value(), errorOf(partner));
  const dwe::session::EndingGift gift{
      .slot = 39, .species = "foe", .techniques = {"punch", "shot"}};
  REQUIRE_FALSE(session->progress().gameCleared());
  const auto cleared = dwe::session::clearGame(*session, registry, *adapters.battle, gift, "fila");
  REQUIRE_MESSAGE(cleared.has_value(), errorOf(cleared));
  CHECK(session->progress().gameCleared());
  REQUIRE(registry.at(39).has_value());
  const dwe::session::RegisteredPartner& record = *registry.at(39);
  CHECK(record.species == "foe");
  CHECK(record.name == partner->name);
  CHECK(record.hp == partner->hp);
  CHECK(record.brains == partner->brains);
  CHECK(record.discipline == partner->discipline);
  CHECK(record.techniques.at(0) == "punch");
  CHECK(record.techniques.at(1) == "shot");
  CHECK_FALSE(record.techniques.at(2).has_value());
  // Without a gift the game is finished all the same and nothing is registered.
  dwe::session::BattleRegistry empty;
  REQUIRE(dwe::session::clearGame(*session, empty, *adapters.battle, std::nullopt, std::nullopt));
  CHECK(session->progress().gameCleared());
  CHECK_FALSE(empty.at(39).has_value());
}

TEST_CASE("the partner's moves go in the save and come back") {
  const TestPacks packs;
  BattleRigAdapters saving;
  auto saved = sessionWithBattle(packs, saving);
  REQUIRE(saving.battle->finish(*saved, victory()).has_value());
  REQUIRE(saving.battle->moveBook().equip(*saved, 2, 2).has_value());
  auto file = saved->saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  REQUIRE(file->sections.contains("moves"));
  CHECK(movesLoadedFrom(packs, *file) == saving.battle->moveBook().moves());
}

TEST_CASE("learn_all: the partner learns every move its species can learn, once, and saves them") {
  const TestPacks packs;
  BattleRigAdapters saving;
  auto saved = sessionWithBattle(packs, saving);
  // The made-up list's moves the catalog marks learnable: no finisher, no gap, each once.
  const DigimonTable table = madeUpDigimon();
  const DigimonRow* row = table.find("agum");
  REQUIRE(row != nullptr);
  CHECK(dwe::session::learnableMoves(*row, saving.battle->tables().catalog()) ==
        std::vector<std::string>{"punch", "shot", "dynamite_kick", "war_cry", "poison_bite"});
  const PartnerMoves before = saving.battle->moveBook().moves();
  const std::vector<std::string> learned = saving.battle->moveBook().learnAllMoves(*saved);
  // Each as learnMove teaches it: dynamite_kick brings its pair; what it knew is not new.
  for (const std::string_view move :
       {"punch", "shot", "dynamite_kick", "dynamite_kick_48", "war_cry", "poison_bite"}) {
    CAPTURE(move);
    CHECK(dwe::session::knows(saving.battle->moveBook().moves(), move));
    CHECK(std::ranges::contains(learned, move) != dwe::session::knows(before, move));
  }
  CHECK_FALSE(dwe::session::knows(saving.battle->moveBook().moves(), "big_finish"));
  CHECK(saving.battle->moveBook().moves().learned.size() == 6);
  CHECK(saving.battle->moveBook().moves().equipped == before.equipped);
  // Again: nothing new.
  CHECK(saving.battle->moveBook().learnAllMoves(*saved).empty());
  CHECK(saving.battle->moveBook().moves().learned.size() == 6);
  // They can be equipped, and go in the save.
  REQUIRE(saving.battle->moveBook().equip(*saved, 1, 8).has_value());
  REQUIRE(saving.battle->moveBook().equip(*saved, 2, 3).has_value());
  auto file = saved->saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  CHECK(movesLoadedFrom(packs, *file) == saving.battle->moveBook().moves());
}

TEST_CASE("the moves' save form is checked: four places, positions in the list") {
  auto node = dwe::core::parseYaml("learned: [punch]\nequipped: [0, null, null]\n");
  REQUIRE(node.has_value());
  CHECK_FALSE(dwe::session::partnerMovesFromYaml(*node).has_value());
  node = dwe::core::parseYaml("learned: [shot, punch, shot]\nequipped: [0, null, 16, null]\n");
  REQUIRE(node.has_value());
  CHECK_FALSE(dwe::session::partnerMovesFromYaml(*node).has_value());
  node = dwe::core::parseYaml("learned: [shot, punch, shot]\nequipped: [0, null, 15, null]\n");
  REQUIRE(node.has_value());
  const auto moves = dwe::session::partnerMovesFromYaml(*node);
  REQUIRE_MESSAGE(moves.has_value(), errorOf(moves));
  CHECK(moves->learned == std::vector<std::string>{"punch", "shot"});
}
