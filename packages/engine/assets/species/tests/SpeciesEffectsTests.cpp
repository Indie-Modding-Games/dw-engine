#include <DigimonTable.hpp>
#include <FileSystem.hpp>
#include <SpeciesEffects.hpp>
#include <SpeciesFolder.hpp>

#include <doctest/doctest.h>

#include <string>
#include <string_view>

#include "SpeciesMount.hpp"

namespace dwe::species {

namespace {

using assets::EffectPoint;
using assets::SpeciesEffects;
using test_support::TempFolder;

assets::DigimonTable effectsTableOf(const test::SpeciesMount& mount) {
  REQUIRE_MESSAGE(mount.files, mount.error);
  auto table = assets::loadDigimonTable(*mount.files, *assets::AssetId::parse("data/digimon"));
  REQUIRE_MESSAGE(table, table.error().message);
  return std::move(*table);
}

std::string errorOf(std::string_view effects) {
  const TempFolder folder;
  test::writeSpecies(folder, "sample.pebble", {}, effects);
  const auto read = SpeciesFolder::read(assets::DiskFileSystem{}, folder.path() / "sample.pebble");
  return read ? std::string{} : read.error().message;
}

} // namespace

TEST_CASE("where the effects start on a species goes from its folder to its table row") {
  const TempFolder folder;
  test::writeSpecies(folder, "sample.pebble", {}, R"(battle:
  special: [2, null, null]
  effects:
    like: rock
    origins:
      - { from: [3, 110, -140, 0], to: [4, 1, -30, -152] }
      - { from: [3], to: [5, 0, 0, -51] }
    origin: [4, 0, -10, -60]
    always: true
)");
  test::writeSpecies(folder, "sample.stone");
  const test::SpeciesMount mount{folder};
  const assets::DigimonTable table = effectsTableOf(mount);
  const assets::DigimonRow* pebble = table.find("sample:pebble");
  REQUIRE(pebble != nullptr);
  CHECK(pebble->special.at(0) == 2);
  CHECK(pebble->effects ==
        SpeciesEffects{.like = "rock",
                       .origins = {{.bone = 3,
                                    .offset = {{110, -140, 0}},
                                    .to = {.bone = 4, .offset = {1, -30, -152}}},
                                   {.bone = 3, .to = {.bone = 5, .offset = {0, 0, -51}}}},
                       .origin = EffectPoint{.bone = 4, .offset = {0, -10, -60}},
                       .always = true});
  CHECK(assets::addedSpecies(*pebble));
  const assets::DigimonRow* stone = table.find("sample:stone");
  REQUIRE(stone != nullptr);
  CHECK(stone->effects == SpeciesEffects{});
}

TEST_CASE("a wrong effects block names its file") {
  for (const std::string_view effects :
       {"battle: { effects: { likes: rock } }\n", "battle: { effects: { origin: [1, 2] } }\n",
        "battle: { effects: { origin: [-1, 0, 0, 0] } }\n",
        "battle: { effects: { origins: [{ from: [3] }] } }\n"}) {
    CAPTURE(effects);
    CHECK(errorOf(effects).find("species.yaml") != std::string::npos);
  }
}

} // namespace dwe::species
