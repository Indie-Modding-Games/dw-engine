#include <dwe/assets/move_table.hpp>
#include <dwe/game/battle/moves.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <format>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "../fixture.hpp"
#include "ExtractedTables.hpp"
#include "GoldenFile.hpp"

// The battle's catalogue of techniques, as the move table's loader and MoveCatalog read it: power,
// MP cost and the frames a hit keeps its target from being hit again, against golden files
// (DWE_UPDATE_GOLDEN=1 rewrites them).
using namespace battle_test;

namespace {

std::filesystem::path standInGolden() {
  return std::filesystem::path{DWE_BATTLE_GOLDEN} / "techniques.golden";
}

std::filesystem::path discGolden() {
  return std::filesystem::path{DWE_LOCAL_GOLDEN} / "techniques-disc.golden";
}

// The text of data/moves for a table, as the extractor writes it.
std::string movesYaml(const dwe::assets::MoveTable& table) {
  std::string yaml = "moves:\n";
  for (const dwe::assets::MoveEntry& move : table.entries()) {
    std::format_to(std::back_inserter(yaml),
                   "- id: \"{}\"\n  index: {}\n  name: \"{}\"\n  distance: {}\n  power: {}\n"
                   "  mp_cost: {}\n  iframes: {}\n  range: {}\n  special: {}\n  status: {}\n"
                   "  accuracy: {}\n  status_chance: {}\n  unknown_0d: {}\n  unknown_0e: {}\n"
                   "  unknown_0f: {}\n",
                   move.id, move.index, move.name.value_or(move.id), move.distance, move.power,
                   move.mpCost, move.iframes, move.range, move.special, move.status, move.accuracy,
                   move.statusChance, move.flags, move.unknown0e, move.unknown0f);
    if (move.learnChances) {
      const auto& chances = *move.learnChances;
      std::format_to(std::back_inserter(yaml), "  learn_chances: [{}, {}, {}]\n", chances[0],
                     chances[1], chances[2]);
    }
  }
  return yaml;
}

std::string catalogueText(const MoveCatalog& catalogue) {
  std::string text = "id index power mp iframes range special status accuracy finisher learnable\n";
  for (MoveRef ref = 0; ref < catalogue.size(); ++ref) {
    const BattleMove& move = catalogue.at(ref);
    std::format_to(std::back_inserter(text), "{} {} {} {} {} {} {} {} {} {} {}\n", move.id,
                   move.index, move.power, move.mpCost, move.iframes, static_cast<int>(move.range),
                   move.special, static_cast<int>(move.status), move.accuracy,
                   move.finisher ? 1 : 0, move.learnable ? 1 : 0);
  }
  return text;
}

// The fixture's moves, each with its own hit frames.
dwe::assets::MoveTable standInTable() {
  constexpr std::int32_t HitFrameSteps = 7;
  const dwe::assets::MoveTable fixture = testMoveTable();
  std::vector<dwe::assets::MoveEntry> moves(fixture.entries().begin(), fixture.entries().end());
  for (dwe::assets::MoveEntry& move : moves) {
    move.iframes = 4 + (move.index % HitFrameSteps);
  }
  return dwe::assets::MoveTable{std::move(moves)};
}

MoveCatalog catalogueOf(const dwe::assets::MoveTable& table) {
  auto built = MoveCatalog::build(table, originalRules());
  REQUIRE_MESSAGE(built, errorOf(built));
  return std::move(*built);
}

} // namespace

TEST_CASE("the techniques of a stand-in move table read as their golden catalogue") {
  const auto table = dwe::assets::parseMoveTable(movesYaml(standInTable()));
  REQUIRE_MESSAGE(table, errorOf(table));
  const MoveCatalog catalogue = catalogueOf(*table);
  CHECK(catalogue.size() == testMoveTable().entries().size());
  checkAgainstGolden(standInGolden(), catalogueText(catalogue));
}

TEST_CASE("the user's disc, extracted: the techniques catalogue keeps its local golden file") {
  const auto tables = extractedTables();
  if (!tables) {
    return;
  }
  const MoveCatalog catalogue = catalogueOf(tables->moves);
  REQUIRE(catalogue.size() > 0);
  const std::string text = catalogueText(catalogue);
  if (!std::filesystem::exists(discGolden())) {
    writeGolden(discGolden(), text);
  }
  checkAgainstGolden(discGolden(), text);
}
