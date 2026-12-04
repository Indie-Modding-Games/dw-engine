// What the load report computes besides the mount (D11): the essential species of the game's own
// packs and the mod maps' spawns of species that are not installed.

#include <dwe/assets/file_system.hpp>
#include <dwe/assets/virtual_file_system.hpp>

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

#include "TestPackMount.hpp"
#include "core/content/EssentialContent.hpp"
#include "core/content/MapSpawnCheck.hpp"
#include "packages/engine/assets/tests/map_documents.hpp"

namespace dwe::app {
namespace {

std::string standInTable(std::string_view role) {
  std::ifstream stream{std::filesystem::path{DWE_STAND_IN_TABLES} / std::format("{}.yaml", role)};
  return {std::istreambuf_iterator<char>{stream}, {}};
}

// An NPC slot of a map's data, naming a species.
std::string npc(std::string_view species) {
  return std::format(R"(
- type_id: 117
  digimon: "{}"
  follow_mode: 1
  position: {{x: 0, y: 0, z: 0}}
  rotation: {{x: 0, y: 0, z: 0}}
  tracking_range: 1000
  unknown_12: 0
  script_id: 5
  hp: 500
  mp: 500
  current_hp: 500
  current_mp: 500
  off: 50
  def: 50
  speed: 50
  brain: 50
  bits: 100
  charge_mode: 1
  unknown_2a: 1
  moves: [46, 51, 53, 255]
  moves_prio: [50, 30, 20, 0]
  flee: {{x: 0, y: 0, z: 0}}
  ai_sections: [0, -1, -1, -1, -1, -1, -1, -1]
  waypoints: [])",
                     species);
}

// A base pack with the made-up species, a rule and a story script naming two of them and a map
// naming a missing one; a mod with a map patch naming one installed and one missing species.
class ReportPacks {
public:
  ReportPacks() {
    memory_.addFile("base/pack.yaml", "id: base\nversion: 0.1.0\nlayer: base\n");
    memory_.addFile("base/data/digimon.yaml", standInTable("digimon"));
    memory_.addFile("base/data/maps.yaml", assets::testing::FixtureTable);
    memory_.addFile("base/rules/original/new_game.yaml", "partner: \"agum\"\n");
    memory_.addFile("base/story/opening.lua", "story.load_species_model(\"bota\")\n");
    memory_.addFile("base/map/room08/data.yaml", assets::testing::fixtureMap("null", npc("gone")));
    memory_.addFile("mod/pack.yaml",
                    "id: mod\nversion: 1.0.0\nlayer: mods\npriority: 1\napi: \"1.x\"\n");
    memory_.addFile("mod/rules/original/new_game.yaml", "partner: \"puni\"\n");
    memory_.addFile("mod/map/twna01/data.yaml",
                    assets::testing::fixtureMap("null", npc("agum") + npc("sample:gone")));
    const std::array<assets::PackLocation, 2> packs{
        assets::PackLocation{.fileSystem = &memory_,
                             .root = "base",
                             .fillsGaps = false,
                             .origin = assets::PackOrigin::Engine},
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

TEST_CASE("a mod map's spawn of a species that is not installed is skipped; the base maps' are not "
          "checked") {
  const ReportPacks packs;
  const std::vector<SkippedSpawn> skipped = modSpawnsWithoutSpecies(packs.files());
  REQUIRE(skipped.size() == 1);
  CHECK(skipped.front() == SkippedSpawn{.map = "twna01", .slot = 1, .species = "sample:gone"});
}

} // namespace
} // namespace dwe::app
