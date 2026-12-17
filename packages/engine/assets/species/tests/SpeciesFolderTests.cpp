#include <AssetsImage.hpp>
#include <SpeciesFolder.hpp>
#include <TestSupportGlb.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <string_view>
#include <vector>

#include "SpeciesFixture.hpp"

namespace dwe::species {

namespace {

using test_support::TempFolder;

constexpr std::string_view FolderFromBase = R"(from:
  - species: species_a
    requires: { stats: { defense: 150 }, care_mistakes: { max: 3 }, weight: 25, battles: { min: 10 } }
    priority: 40
to:
  - species: other.stone
)";

core::Result<SpeciesFolder> readFolder(const TempFolder& root, std::string_view id) {
  const assets::DiskFileSystem disk;
  return SpeciesFolder::read(disk, root.path() / id);
}

} // namespace

TEST_CASE("a species folder reads its species, edges, chart hint and texts") {
  const TempFolder root;
  test::writeSpecies(root, "sample.pebble", FolderFromBase);
  root.write("sample.pebble/chart.yaml", "near: species_a\n");
  const auto folder = readFolder(root, "sample.pebble");
  REQUIRE_MESSAGE(folder, folder.error().message);
  CHECK(folder->id().str() == "sample.pebble");
  CHECK(folder->definition().level == 4);
  CHECK(folder->definition().stats.hp == 1200);
  CHECK(folder->chart().near == "species_a");
  REQUIRE(folder->edges().size() == 2);
  const SpeciesEdge& in = folder->edges()[0];
  CHECK(in.from == "species_a");
  CHECK(in.to == "sample:pebble");
  CHECK(in.priority == 40);
  CHECK(in.requirements.stats->defense == 150);
  CHECK(in.requirements.careMistakesMax == 3);
  CHECK(in.requirements.battlesMin == 10);
  CHECK(folder->edges()[1].to == "other:stone");
  CHECK(folder->text("es").name == "pebble es");
  CHECK(folder->text("ja").name == "pebble en");
}

TEST_CASE("a species folder without its model, or named after another id, does not read") {
  const TempFolder root;
  test::writeSpecies(root, "sample.pebble");
  std::filesystem::remove(root.path() / "sample.pebble/model.glb");
  const auto missing = readFolder(root, "sample.pebble");
  REQUIRE_FALSE(missing);
  CHECK(missing.error().message.find("model.glb is missing") != std::string::npos);

  root.write("sample.other/species.yaml", test::speciesYaml("sample.pebble"));
  root.write("sample.other/model.glb", test::ModelBytes);
  root.write("sample.other/contract.yaml", test::contractYaml("sample:other"));
  root.write("sample.other/text/en.yaml", "name: Other\n");
  const auto misnamed = readFolder(root, "sample.other");
  REQUIRE_FALSE(misnamed);
  CHECK(misnamed.error().message.find("must be named sample.pebble") != std::string::npos);
}

TEST_CASE("a species folder holds data only, within its limits") {
  const TempFolder root;
  test::writeSpecies(root, "sample.pebble");
  root.write("sample.pebble/logic.lua", "return {}\n");
  const auto withCode = readFolder(root, "sample.pebble");
  REQUIRE_FALSE(withCode);
  CHECK(withCode.error().message.find("only yaml, glb, png and ogg") != std::string::npos);

  std::filesystem::remove(root.path() / "sample.pebble/logic.lua");
  const assets::DiskFileSystem disk;
  const auto tooBig = SpeciesFolder::read(disk, root.path() / "sample.pebble", {.maxFileBytes = 8});
  REQUIRE_FALSE(tooBig);
  CHECK(tooBig.error().message.find("bigger than 8 bytes") != std::string::npos);
}

TEST_CASE("a species model with a texture over the largest side does not read") {
  const TempFolder root;
  test::writeSpecies(root, "sample.pebble");
  const assets::Image image{.width = 4, .height = 2, .pixels = std::vector<std::byte>(4 * 2 * 4)};
  const auto png = assets::encodePng(image);
  REQUIRE(png.has_value());
  const std::vector<std::byte> glb = test_support::glbWithPng(*png);
  root.write("sample.pebble/model.glb",
             std::string_view{reinterpret_cast<const char*>(glb.data()), glb.size()});
  const assets::DiskFileSystem disk;
  const auto large =
      SpeciesFolder::read(disk, root.path() / "sample.pebble", {.maxTextureSide = 3});
  REQUIRE_FALSE(large);
  CHECK(large.error().message.find("model.glb: a 4x2 texture, larger than 3x3") !=
        std::string::npos);
  CHECK(SpeciesFolder::read(disk, root.path() / "sample.pebble", {.maxTextureSide = 4}));
  CHECK(SpeciesFolderLimits{}.maxTextureSide == 2048);
}

TEST_CASE("a species of another format or level, or an edge to itself, does not read") {
  const TempFolder root;
  test::writeSpecies(root, "sample.pebble");
  root.write("sample.pebble/species.yaml", "format: 2\nid: sample.pebble\nlevel: 4\n");
  CHECK_FALSE(readFolder(root, "sample.pebble"));
  root.write("sample.pebble/species.yaml", "format: 1\nid: sample.pebble\nlevel: 9\n");
  CHECK_FALSE(readFolder(root, "sample.pebble"));
  root.write("sample.pebble/species.yaml", "format: 1\nid: sample.pebble\nlevel: 7\n");
  CHECK_FALSE(readFolder(root, "sample.pebble"));
  root.write("sample.pebble/species.yaml", test::speciesYaml("sample.pebble"));
  root.write("sample.pebble/evolution.yaml", "to:\n  - species: sample.pebble\n");
  CHECK_FALSE(readFolder(root, "sample.pebble"));
}

TEST_CASE("a community species may be a Mega (level 6); a disc species stops at Ultimate (5)") {
  const TempFolder root;
  test::writeSpecies(root, "sample.pebble");
  root.write("sample.pebble/species.yaml", "format: 1\nid: sample.pebble\nlevel: 6\n");
  const auto mega = readFolder(root, "sample.pebble");
  REQUIRE_MESSAGE(mega, mega.error().message);
  CHECK(mega->definition().level == 6);

  test::writeSpecies(root, "species_z");
  root.write("species_z/species.yaml", "format: 1\nid: species_z\nlevel: 5\noriginal: {}\n");
  const auto ultimate = readFolder(root, "species_z");
  REQUIRE_MESSAGE(ultimate, ultimate.error().message);
  root.write("species_z/species.yaml", "format: 1\nid: species_z\nlevel: 6\noriginal: {}\n");
  CHECK_FALSE(readFolder(root, "species_z"));
}

TEST_CASE("a species may keep its model out of the chibi style") {
  const TempFolder root;
  test::writeSpecies(root, "sample.pebble");
  const auto unsaid = readFolder(root, "sample.pebble");
  REQUIRE_MESSAGE(unsaid, unsaid.error().message);
  CHECK(unsaid->definition().chibi);
  root.write("sample.pebble/species.yaml", test::speciesYaml("sample.pebble", "chibi: false\n"));
  const auto out = readFolder(root, "sample.pebble");
  REQUIRE_MESSAGE(out, out.error().message);
  CHECK_FALSE(out->definition().chibi);
  root.write("sample.pebble/species.yaml", test::speciesYaml("sample.pebble", "chibi: off\n"));
  CHECK_FALSE(readFolder(root, "sample.pebble"));
}

TEST_CASE("species ids are author.name (a disc one just name) and map to the tables' author:name") {
  const auto id = SpeciesId::parse("sample.pebble");
  REQUIRE(id);
  CHECK(id->contentId() == "sample:pebble");
  CHECK(id->assetFolder() == "digimon/sample/pebble");
  CHECK(SpeciesId::fromContentId("sample:pebble") == *id);
  CHECK_FALSE(SpeciesId::fromContentId("species_a"));
  const auto original = SpeciesId::parse("pebble");
  REQUIRE(original);
  CHECK(original->isOriginal());
  CHECK(original->contentId() == "pebble");
  CHECK(original->assetFolder() == "digimon/pebble");
  CHECK_FALSE(id->isOriginal());
  CHECK_FALSE(SpeciesId::parse("../x.y"));
  CHECK_FALSE(SpeciesId::parse("Sample.pebble"));
}

} // namespace dwe::species
