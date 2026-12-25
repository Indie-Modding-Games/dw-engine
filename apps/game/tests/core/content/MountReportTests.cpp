// What the load report computes besides the mount (D11): the essential species of the game's own
// packs, and the spawns of a map whose species is not installed.

#include <AssetId.hpp>
#include <DigimonTable.hpp>
#include <FileSystem.hpp>
#include <LoadReport.hpp>
#include <MapDocument.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <array>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "StandInBasePacks.hpp"
#include "TestPackMount.hpp"
#include "core/content/EssentialContent.hpp"
#include "core/content/MapSpawnCheck.hpp"
#include "packages/engine/assets/tests/map_documents.hpp"

namespace dwe::app {
namespace {

std::string mountStandInTable(std::string_view role) {
  std::ifstream stream{std::filesystem::path{DWE_STAND_IN_TABLES} / std::format("{}.yaml", role)};
  return {std::istreambuf_iterator<char>{stream}, {}};
}

// A base pack with the made-up species, a rule and a story script naming two of them and a map
// naming a missing one; a mod with a map patch naming one installed and one missing species.
class ReportPacks {
public:
  ReportPacks() {
    memory_.addFile("base/pack.yaml", test_support::StandInBaseManifest);
    memory_.addFile("base/data/digimon.yaml", mountStandInTable("digimon"));
    memory_.addFile("base/data/maps.yaml", assets::testing::FixtureTable);
    memory_.addFile("base/rules/original/new_game.yaml", "partner: \"agum\"\n");
    memory_.addFile("base/story/opening.lua", "story.load_species_model(\"bota\")\n");
    memory_.addFile("base/map/room08/data.yaml",
                    assets::testing::fixtureMap("null", assets::testing::fixtureNpc("gone")));
    memory_.addFile("mod/pack.yaml",
                    "id: mod\nversion: 1.0.0\nlayer: mods\npriority: 1\napi: \"1.x\"\n");
    memory_.addFile("mod/rules/original/new_game.yaml", "partner: \"puni\"\n");
    memory_.addFile(
        "mod/map/twna01/data.yaml",
        assets::testing::fixtureMap("null", assets::testing::fixtureNpc("agum") +
                                                assets::testing::fixtureNpc("sample:gone")));
    const std::array<assets::PackLocation, 2> packs{
        test_support::enginePack(memory_, "base"),
        assets::PackLocation{.fileSystem = &memory_, .root = "mod"}};
    files_ = test_support::mountTestPacks(packs);
  }

  [[nodiscard]] const assets::VirtualFileSystem& files() const { return *files_; }

private:
  assets::MemoryFileSystem memory_;
  std::unique_ptr<assets::VirtualFileSystem> files_;
};

TEST_CASE("the essential species are the ones the game's own rules, maps and story name") {
  const ReportPacks packs;
  const std::vector<EssentialSpecies> essentials = essentialSpecies(packs.files());
  std::vector<std::string> ids;
  for (const EssentialSpecies& essential : essentials) {
    ids.push_back(essential.species);
  }
  CHECK(ids == std::vector<std::string>{"agum", "bota"});
}

TEST_CASE("a map's spawn of a species that is not installed is noted once, when it is entered") {
  const ReportPacks packs;
  const auto table =
      assets::loadDigimonTable(packs.files(), *assets::AssetId::parse("data/digimon"));
  const auto map = assets::loadMapDocument(packs.files(), "twna01");
  REQUIRE(table);
  REQUIRE(map);
  const std::vector<SkippedSpawn> skipped = spawnsWithoutSpecies("twna01", map->npcs, *table);
  REQUIRE(skipped.size() == 1);
  CHECK(skipped.front() == SkippedSpawn{.map = "twna01", .slot = 1, .species = "sample:gone"});

  modules::LoadReport report;
  reportSkippedSpawns(skipped, report);
  reportSkippedSpawns(skipped, report);
  REQUIRE(report.notes().size() == 1);
  CHECK(report.notes().front().what == "map twna01 slot 1");
  CHECK(report.notes().front().why == "species sample:gone is not installed");
}

} // namespace
} // namespace dwe::app
