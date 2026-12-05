#include <AssetsPak.hpp>
#include <CoreYaml.hpp>
#include <FileSystem.hpp>
#include <GameClock.hpp>
#include <JsonSchema.hpp>
#include <Ruleset.hpp>
#include <SpeciesExtra.hpp>
#include <TestSupportUserAssets.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <optional>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "ruleset_fixture.hpp"

namespace dwe::ruleset {

namespace {

using testing::errorOf;

std::string_view textOf(std::span<const std::byte> bytes) {
  return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

// The tables the original ruleset names, by role (rules/original/ruleset.yaml).
constexpr std::array<std::string_view, 8> OriginalTables{
    "digimon", "evolution", "raise", "training", "moves", "items", "item_effects", "shops"};

// The schema the packs give a table: that of the last rule whose patterns match its id.
std::string schemaOf(const assets::VirtualFileSystem& vfs, const assets::AssetId& id) {
  std::string schema;
  for (const assets::MountedPack& pack : vfs.packs()) {
    for (const assets::SchemaRule& rule : pack.manifest.schemas) {
      if (std::ranges::any_of(rule.ids, [&](const std::string& pattern) {
            return assets::matchesIdPattern(pattern, id);
          })) {
        schema = rule.schema;
      }
    }
  }
  return schema;
}

} // namespace

TEST_CASE("the game pack's original ruleset loads, with the clock of the original") {
  const assets::DiskFileSystem disk;
  // The game pack depends on base; a stand-in base pack with empty tables lets it mount without the
  // disc.
  assets::MemoryFileSystem memory;
  memory.addFile("base/pack.yaml", "id: base\nversion: 0.1.0\nlayer: base\n");
  for (const std::string_view role : OriginalTables) {
    memory.addFile(std::format("base/data/{}.yaml", role), std::format("{}: []\n", role));
  }
  const std::array<assets::PackLocation, 2> packs{
      assets::PackLocation{.fileSystem = &memory,
                           .root = "base",
                           .fillsGaps = false,
                           .origin = assets::PackOrigin::Engine},
      assets::PackLocation{.fileSystem = &disk,
                           .root = DWE_GAME_PACK,
                           .fillsGaps = false,
                           .origin = assets::PackOrigin::Engine}};
  const auto vfs = assets::VirtualFileSystem::mount(packs);
  REQUIRE_MESSAGE(vfs.has_value(), errorOf(vfs));
  const auto ruleset = loadRuleset(*vfs, OriginalRuleset);
  REQUIRE_MESSAGE(ruleset.has_value(), errorOf(ruleset));
  CHECK(ruleset->info().chain == std::vector<std::string>{"original"});
  for (const std::string_view role : OriginalTables) {
    REQUIRE_MESSAGE(ruleset->table(role) != nullptr, role);
    CHECK(ruleset->table(role)->str() == std::format("data/{}", role));
  }
  CHECK(ruleset->section("care") != nullptr);
  const auto clock = readClockRules(*ruleset);
  REQUIRE_MESSAGE(clock.has_value(), errorOf(clock));
  // clock.c: tickGameClock and initializeClockData.
  CHECK(clock->framesPerMinute == 20);
  CHECK(clock->daysPerYear == 30);
  CHECK(clock->yearLimit == 100);
  CHECK(clock->start == GameTime{.year = 0, .day = 0, .hour = 8, .minute = 0});
  // utils2.c: entityGetTechFromAnim: type 0x3C's clip 0x3C (slot 14) is technique 0x70.
  const auto techniques = readSlotTechniques(*ruleset);
  REQUIRE_MESSAGE(techniques.has_value(), errorOf(techniques));
  CHECK(*techniques == std::vector<SlotTechnique>{
                           {.species = "hkab", .slot = 14, .move = "high_electro_shocker"}});
}

// Runs only when DWE_CONTENT names a content folder: every path that builds a fighter (wild, story,
// cup rival, partner, versus) reads the species table loadPatchedDigimonTable gives.
TEST_CASE(
    "the user's disc, extracted: H-Kabuterimon's finisher slot loads as High Electro Shocker") {
  const std::optional<std::filesystem::path> mountedContent = dwe::test_support::userContent();
  if (!mountedContent) {
    MESSAGE("DWE_CONTENT is not set: skipping the test on the extracted content");
    return;
  }
  const assets::DiskFileSystem disk;
  auto found = assets::findPacks(disk, *mountedContent);
  REQUIRE_MESSAGE(found.has_value(), errorOf(found));
  found->packs.push_back({.path = DWE_GAME_PACK, .kind = assets::FoundPack::Kind::Folder});
  const auto opened = assets::openPacks(disk, found->packs, dwe::assets::PackOrigin::Engine);
  REQUIRE_MESSAGE(opened.has_value(), errorOf(opened));
  const auto vfs = assets::VirtualFileSystem::mount(opened->locations);
  REQUIRE_MESSAGE(vfs.has_value(), errorOf(vfs));
  const auto ruleset = loadRuleset(*vfs, OriginalRuleset);
  REQUIRE_MESSAGE(ruleset.has_value(), errorOf(ruleset));
  const auto table = loadPatchedDigimonTable(*vfs, *ruleset);
  REQUIRE_MESSAGE(table.has_value(), errorOf(table));
  const assets::DigimonRow* row = table->find("hkab");
  REQUIRE(row != nullptr);
  CHECK(row->moves.at(14) == std::optional<std::string>{"high_electro_shocker"});
  const assets::DigimonRow* kabuterimon = table->find("kabu");
  if (kabuterimon != nullptr) {
    CHECK(std::ranges::count(kabuterimon->moves,
                             std::optional<std::string>{"high_electro_shocker"}) == 0);
  }
}

// Runs only when DWE_CONTENT names a content folder (packages/tooling/dev.sh mounts it). R3.2: the
// tables of the original ruleset are the ones dwx extracts from the disc: each is in the base pack
// and follows the schema the base pack gives it.
TEST_CASE(
    "the user's disc, extracted: every table of the original ruleset is in the base pack and follows its schema") {
  const std::optional<std::filesystem::path> mountedContent = dwe::test_support::userContent();
  if (!mountedContent) {
    MESSAGE("DWE_CONTENT is not set: skipping the test on the extracted content");
    return;
  }
  const std::filesystem::path& content = *mountedContent;
  const assets::DiskFileSystem disk;
  auto found = assets::findPacks(disk, content);
  REQUIRE_MESSAGE(found.has_value(), errorOf(found));
  found->packs.push_back({.path = DWE_GAME_PACK, .kind = assets::FoundPack::Kind::Folder});
  const auto opened = assets::openPacks(disk, found->packs, dwe::assets::PackOrigin::Engine);
  REQUIRE_MESSAGE(opened.has_value(), errorOf(opened));
  const auto vfs = assets::VirtualFileSystem::mount(opened->locations);
  REQUIRE_MESSAGE(vfs.has_value(), errorOf(vfs));
  const auto ruleset = loadRuleset(*vfs, OriginalRuleset);
  REQUIRE_MESSAGE(ruleset.has_value(), errorOf(ruleset));
  CHECK(ruleset->tables().size() == OriginalTables.size());

  constexpr std::array<std::string_view, 2> Annotations{"assetReference", "entryReference"};
  for (const auto& [role, id] : ruleset->tables()) {
    CAPTURE(role);
    const std::string schemaName = schemaOf(*vfs, id);
    REQUIRE_MESSAGE(!schemaName.empty(),
                    std::format("no schema rule of the packs matches {}", id.str()));
    const auto schemaBytes = disk.readFile(std::filesystem::path{DWE_SCHEMA_DIR} /
                                           std::format("{}.schema.json", schemaName));
    REQUIRE_MESSAGE(schemaBytes.has_value(), errorOf(schemaBytes));
    const auto schemaText = core::parseYaml(textOf(*schemaBytes));
    REQUIRE_MESSAGE(schemaText.has_value(), errorOf(schemaText));
    const auto schema = core::JsonSchema::compile(*schemaText, Annotations);
    REQUIRE_MESSAGE(schema.has_value(), errorOf(schema));

    const auto bytes = vfs->read(id);
    REQUIRE_MESSAGE(bytes.has_value(), errorOf(bytes));
    const auto table = core::parseYaml(textOf(*bytes));
    REQUIRE_MESSAGE(table.has_value(), errorOf(table));
    const core::SchemaReport report = schema->check(*table);
    for (const core::SchemaProblem& problem : report.problems) {
      FAIL_CHECK(std::format("{} {}:{}: {}: {}", id.str(), problem.line, problem.column,
                             problem.path, problem.message));
    }
    // Each table has lists of rows, and none of the original's is empty.
    REQUIRE(table->isMapping());
    CHECK_FALSE(table->entries().empty());
    for (const core::YamlEntry& entry : table->entries()) {
      CHECK_MESSAGE((!entry.value.isSequence() || !entry.value.items().empty()), entry.key);
    }
  }
}

} // namespace dwe::ruleset
