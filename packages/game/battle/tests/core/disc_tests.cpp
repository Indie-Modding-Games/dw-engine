#include <AssetId.hpp>
#include <AssetsPak.hpp>
#include <BattleSimulation.hpp>
#include <DigimonTable.hpp>
#include <FileSystem.hpp>
#include <TestSupportUserAssets.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

#include "../fixture.hpp"
#include "ExtractedTables.hpp"

using namespace battle_test;

namespace {

} // namespace

TEST_CASE("the user's disc, extracted: every move builds into the battle catalog") {
  const auto tables = extractedTables();
  if (!tables) {
    return;
  }
  const auto catalog = MoveCatalog::build(tables->moves, originalRules());
  REQUIRE_MESSAGE(catalog, errorOf(catalog));
  CHECK(catalog->size() == tables->moves.entries().size());
  std::int32_t finishers = 0;
  for (MoveRef ref = 0; ref < catalog->size(); ++ref) {
    finishers += catalog->at(ref).finisher ? 1 : 0;
  }
  CHECK(finishers > 0);
}

TEST_CASE("the user's disc, extracted: species fight each other to an end, pair by pair") {
  const auto tables = extractedTables();
  if (!tables) {
    return;
  }
  const auto catalog = MoveCatalog::build(tables->moves, originalRules());
  REQUIRE_MESSAGE(catalog, errorOf(catalog));
  std::vector<const dwe::assets::DigimonRow*> fighters;
  for (const dwe::assets::DigimonRow& entry : tables->digimon.digimon) {
    if (entry.radius > 0 && entry.level > 0 && entry.moves.front()) {
      fighters.push_back(&entry);
    }
  }
  REQUIRE(fighters.size() > 10);
  constexpr std::size_t Stride = 7;
  std::int32_t battles = 0;
  for (std::size_t a = 0; a < fighters.size(); a += Stride) {
    for (std::size_t b = 0; b < fighters.size(); b += Stride) {
      BattleSetup setup;
      setup.partner = speciesFighter(*fighters[a], *catalog, {.x = 0, .z = 0});
      setup.enemies.push_back(speciesFighter(*fighters[b], *catalog, {.x = 0, .z = 900}));
      setup.condition.discipline = 50;
      const auto rates =
          runBattles(setup, originalRules(), *catalog, [] { return originalStrategies(); },
                     {.count = 1, .firstSeed = (a * 1000) + b, .frameLimit = DefaultFrameLimit});
      REQUIRE_MESSAGE(rates, errorOf(rates));
      CHECK_MESSAGE(rates->unfinished == 0, fighters[a]->id, " against ", fighters[b]->id);
      ++battles;
    }
  }
  MESSAGE(battles, " battles");
}
