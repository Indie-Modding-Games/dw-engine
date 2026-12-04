#include <dwe/assets/digimon_table.hpp>
#include <dwe/assets/raise_table.hpp>

#include <doctest/doctest.h>

#include <algorithm>

#include "SpeciesMount.hpp"

namespace dwe::species {

namespace {

using test_support::TempFolder;

std::string textAsset(const assets::VirtualFileSystem& files, std::string_view id) {
  auto bytes = files.read(*assets::AssetId::parse(id));
  return bytes ? std::string{reinterpret_cast<const char*>(bytes->data()), bytes->size()} : "";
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
  CHECK(textAsset(*mount.files, "text/es/sample").find("pebble es") != std::string::npos);
  CHECK(mount.files->resolve(*assets::AssetId::parse("digimon/sample/pebble/model")) != nullptr);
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
  std::vector<std::string> loaded;
  for (const SpeciesFolder& species : packs.species()) {
    loaded.push_back(species.id().str());
  }
  CHECK(loaded == std::vector<std::string>{"sample.stone", "sample.pebble"});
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

} // namespace dwe::species
