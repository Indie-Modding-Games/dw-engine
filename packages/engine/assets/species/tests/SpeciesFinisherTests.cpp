#include <DigimonTable.hpp>
#include <MoveTable.hpp>

#include <doctest/doctest.h>

#include <string>

#include "SpeciesMount.hpp"

namespace dwe::species {

namespace {

using test_support::TempFolder;

constexpr std::string_view Finisher = R"(moves: [punch]
specialties: [3, 1]
finisher:
  power: { 3: 150, 4: 240 }
  effect: blaze_blast
  area: true
  dodgeable: true
)";

constexpr std::string_view SpeciesTable = "data/digimon";

assets::DigimonTable speciesTableOf(const test::SpeciesMount& mount) {
  REQUIRE_MESSAGE(mount.files, mount.error);
  auto table = assets::loadDigimonTable(*mount.files, *assets::AssetId::parse(SpeciesTable));
  REQUIRE_MESSAGE(table, table.error().message);
  return std::move(*table);
}

} // namespace

TEST_CASE("a species' finisher and specialties become its pack's move and table row") {
  const TempFolder folder;
  test::writeSpecies(folder, "sample.pebble", {}, Finisher);
  folder.write("sample.pebble/text/es.yaml", "name: \"pebble es\"\nfinisher: \"Golpe roca\"\n");
  folder.write("sample.pebble/text/en.yaml", "name: \"pebble en\"\nfinisher: \"Rock Smash\"\n");
  const test::SpeciesMount mount{folder};
  const assets::DigimonTable table = speciesTableOf(mount);
  const assets::DigimonRow* pebble = table.find("sample:pebble");
  REQUIRE(pebble != nullptr);
  CHECK(pebble->special.at(0) == 3);
  CHECK(pebble->special.at(1) == 1);
  CHECK_FALSE(pebble->special.at(2).has_value());
  CHECK(pebble->moves.at(1) == std::optional<std::string>{"sample:pebble_finisher"});
  const auto moves = assets::loadMoveTable(*mount.files, *assets::AssetId::parse("data/moves"));
  REQUIRE_MESSAGE(moves, moves.error().message);
  const assets::MoveEntry* finisher = moves->find("sample:pebble_finisher");
  REQUIRE(finisher != nullptr);
  CHECK(finisher->power == 240);
  CHECK(finisher->added.finisher);
  CHECK(finisher->added.dodgeable);
  CHECK(finisher->range == 3);
  CHECK(finisher->special == 3);
  CHECK(finisher->added.effect == std::optional<std::string>{"blaze_blast"});
  CHECK(test::textAsset(*mount.files, "text/es/sample").find("Golpe roca") != std::string::npos);
  CHECK(test::textAsset(*mount.files, "text/en/sample").find("move_names.pebble_finisher") !=
        std::string::npos);
}

TEST_CASE("a species without a finisher keeps the one-specialty row and adds no move") {
  const TempFolder folder;
  test::writeSpecies(folder, "sample.stone");
  const test::SpeciesMount mount{folder};
  const assets::DigimonTable table = speciesTableOf(mount);
  const assets::DigimonRow* stone = table.find("sample:stone");
  REQUIRE(stone != nullptr);
  CHECK(stone->special.at(0) == 0);
  CHECK_FALSE(stone->special.at(1).has_value());
  CHECK(test::textAsset(*mount.files, "data/moves").empty());
}

TEST_CASE("a species with a disc species' battle block has its specialties") {
  const TempFolder folder;
  test::writeSpecies(folder, "sample.pebble", {}, "battle: { special: [6, 1, null] }\n");
  test::writeSpecies(folder, "sample.stone", {},
                     "battle: { special: [6, 1, 2] }\nspecialties: [3]\n");
  const test::SpeciesMount mount{folder};
  const assets::DigimonTable table = speciesTableOf(mount);
  const assets::DigimonRow* pebble = table.find("sample:pebble");
  REQUIRE(pebble != nullptr);
  using Specialties = decltype(pebble->special);
  CHECK((pebble->special == Specialties{6, 1}));
  const assets::DigimonRow* stone = table.find("sample:stone");
  REQUIRE(stone != nullptr);
  CHECK((stone->special == Specialties{3}));
}

TEST_CASE("a finisher needs a power for the species' level, and an egg has none") {
  const TempFolder folder;
  test::writeSpecies(folder, "sample.pebble", {}, "finisher: { power: { 5: 300 } }\n");
  test::writeSpecies(folder, "sample.stone", {}, "specialties: []\n");
  const SpeciesPacks packs{folder.path()};
  CHECK(packs.species().empty());
  CHECK(packs.leftOut().size() == 2);
}

} // namespace dwe::species
