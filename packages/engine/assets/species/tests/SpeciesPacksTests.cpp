#include <DigimonTable.hpp>
#include <PackManifest.hpp>
#include <RaiseTable.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "SpeciesMount.hpp"

namespace dwe::species {

namespace {

using test_support::TempFolder;

std::vector<std::string> loadedIds(const SpeciesPacks& packs) {
  std::vector<std::string> loaded;
  for (const SpeciesFolder& species : packs.species()) {
    loaded.push_back(species.id().str());
  }
  return loaded;
}

} // namespace

TEST_CASE("installed species mount as one pack per author, with their table rows and names") {
  const TempFolder folder;
  test::writeSpecies(folder, "sample.pebble");
  test::writeSpecies(folder, "sample.stone");
  test::writeSpecies(folder, "other.leaf");
  const test::SpeciesMount mount{folder};
  REQUIRE_MESSAGE(mount.files, mount.error);
  CHECK(mount.packs->packRoots().size() == 2);
  const auto digimon =
      assets::loadDigimonTable(*mount.files, *assets::AssetId::parse("data/digimon"));
  REQUIRE_MESSAGE(digimon, digimon.error().message);
  const assets::DigimonRow* pebble = digimon->find("sample:pebble");
  REQUIRE(pebble != nullptr);
  CHECK(pebble->name == "pebble en");
  CHECK(pebble->level == 4);
  CHECK(pebble->boneCount == 2);
  CHECK(digimon->find("other:leaf") != nullptr);
  const auto raise = assets::loadRaiseTable(*mount.files, *assets::AssetId::parse("data/raise"));
  REQUIRE_MESSAGE(raise, raise.error().message);
  CHECK(raise->find("sample:stone") != nullptr);
  CHECK(test::textAsset(*mount.files, "text/es/sample").find("pebble es") != std::string::npos);
  CHECK(mount.files->resolve(*assets::AssetId::parse("digimon/sample/pebble/model")) != nullptr);
}

TEST_CASE("care: free reaches the species' raise row, and is off when left out") {
  const TempFolder folder;
  test::writeSpecies(folder, "sample.calm", {}, "care: { free: true }\n");
  test::writeSpecies(folder, "sample.busy");
  const test::SpeciesMount mount{folder};
  REQUIRE_MESSAGE(mount.files, mount.error);
  const auto raise = assets::loadRaiseTable(*mount.files, *assets::AssetId::parse("data/raise"));
  REQUIRE_MESSAGE(raise, raise.error().message);
  REQUIRE(raise->find("sample:calm") != nullptr);
  REQUIRE(raise->find("sample:busy") != nullptr);
  CHECK(raise->find("sample:calm")->free);
  CHECK_FALSE(raise->find("sample:busy")->free);
}

TEST_CASE(
    "the load order turns species on in its order, and a species without its needs is left out") {
  const TempFolder folder;
  test::writeSpecies(folder, "sample.pebble");
  test::writeSpecies(folder, "sample.stone", {}, "requires: [sample.pebble]\n");
  test::writeSpecies(folder, "other.leaf", {}, "requires: [other.root]\n");
  test::writeSpecies(folder, "other.off");
  folder.write("load_order.yaml",
               "format: 1\nenabled: [sample.stone, other.leaf, missing.one, sample.pebble]\n");
  const SpeciesPacks packs{folder.path()};
  CHECK(loadedIds(packs) == std::vector<std::string>{"sample.stone", "sample.pebble"});
  REQUIRE(packs.leftOut().size() == 2);
  CHECK(packs.leftOut()[0].folder == "missing.one");
  CHECK(packs.leftOut()[1].folder == "other.leaf");
  CHECK(packs.leftOut()[1].reason.find("needs other.root") != std::string::npos);
}

TEST_CASE("a species folder that does not read is left out and the others still mount") {
  const TempFolder folder;
  test::writeSpecies(folder, "sample.pebble");
  test::writeSpecies(folder, "sample.broken");
  folder.write("sample.broken/species.yaml", "format: 1\nid: sample.broken\n");
  const test::SpeciesMount mount{folder};
  REQUIRE_MESSAGE(mount.files, mount.error);
  REQUIRE(mount.packs->leftOut().size() == 1);
  CHECK(mount.packs->leftOut()[0].folder == "sample.broken");
  CHECK(mount.packs->species().size() == 1);
}

TEST_CASE(
    "species carried in mods packs load after the player's, and their pack needs the carrier") {
  const TempFolder player;
  const TempFolder carried;
  test::writeSpecies(player, "sample.pebble");
  test::writeSpecies(carried, "sample.stone", {}, "requires: [sample.pebble]\n");
  test::writeSpecies(carried, "sample.pebble");
  test::writeSpecies(carried, "carrier.wave");
  const std::array sources{SpeciesSource{.folder = player.path()},
                           SpeciesSource{.folder = carried.path(), .pack = "expansion_a"}};
  const SpeciesPacks packs{sources};
  CHECK(loadedIds(packs) ==
        std::vector<std::string>{"sample.pebble", "carrier.wave", "sample.stone"});
  REQUIRE(packs.leftOut().size() == 1);
  CHECK(packs.leftOut()[0].folder == "sample.pebble");
  CHECK(packs.leftOut()[0].reason.starts_with("already loaded from"));
  REQUIRE(packs.packRoots().size() == 2);
  CHECK(packs.packRoots()[0] == player.path() / "sample");
  CHECK(packs.packRoots()[1] == carried.path() / "carrier");
  const auto manifestOf = [&](const std::filesystem::path& root) {
    auto bytes = packs.files().readFile(root / "pack.yaml");
    REQUIRE(bytes.has_value());
    auto manifest = assets::parsePackManifest(
        std::string_view{reinterpret_cast<const char*>(bytes->data()), bytes->size()});
    REQUIRE_MESSAGE(manifest.has_value(), manifest.error().message);
    std::vector<std::string> needs;
    for (const assets::PackDependency& dependency : manifest->dependencies) {
      needs.push_back(dependency.id);
    }
    return needs;
  };
  CHECK(manifestOf(packs.packRoots()[0]) ==
        std::vector<std::string>{"base", "game", "expansion_a"});
  CHECK(manifestOf(packs.packRoots()[1]) ==
        std::vector<std::string>{"base", "game", "expansion_a"});
}

} // namespace dwe::species
