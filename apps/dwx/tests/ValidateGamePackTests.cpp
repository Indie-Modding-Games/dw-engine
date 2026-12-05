#include <AssetId.hpp>
#include <CoreYaml.hpp>
#include <FileSystem.hpp>
#include <JsonSchema.hpp>
#include <PackManifest.hpp>
#include <TempFolder.hpp>
#include <TestSupportUserAssets.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <format>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "ValidationFixtures.hpp"
#include "asset_names.hpp"
#include "validate.hpp"

using namespace dwe::dwx;
using namespace dwe::dwx::testing;
using dwe::test_support::TempFolder;

TEST_CASE(
    "every schema the base pack names compiles with the annotation keywords of dwx validate") {
  std::vector<std::string_view> schemas{ManifestSchema};
  for (const auto& rule : names::documentSchemas()) {
    schemas.push_back(rule.schema);
    for (const std::string_view pattern : rule.ids) {
      CHECK_MESSAGE(dwe::assets::checkIdPattern(pattern).has_value(), pattern);
    }
  }
  const std::array<std::string_view, 2> keywords{AssetReferenceKeyword, EntryReferenceKeyword};
  for (const std::string_view name : schemas) {
    const auto text =
        dwe::core::parseYaml(readText(std::format("{}/{}.schema.json", DWE_SCHEMA_DIR, name)));
    REQUIRE_MESSAGE(text.has_value(), name);
    const auto schema = dwe::core::JsonSchema::compile(*text, keywords);
    CHECK_MESSAGE(schema.has_value(), std::format("{}: {}", name, errorOf(schema)));
  }
}

// The game pack's documents against the schemas that the rules of its manifest and of the base pack
// name, with no disc: every one follows its schema and refuses a misspelt key, so no schema lets a
// typo through. A table of texts takes any key: dwx validate checks a translation's keys against
// English instead.
TEST_CASE("every document of the game pack follows its schema, which refuses a misspelt key") {
  const std::filesystem::path pack{DWE_GAME_PACK};
  const auto manifest = dwe::assets::parsePackManifest(readText((pack / "pack.yaml").string()));
  REQUIRE_MESSAGE(manifest.has_value(), errorOf(manifest));
  std::vector<std::pair<std::string, std::string>> rules; // a schema and a pattern of its ids
  for (const auto& rule : manifest->schemas) {
    for (const std::string& pattern : rule.ids) {
      rules.emplace_back(rule.schema, pattern);
    }
  }
  for (const auto& rule : names::documentSchemas()) {
    for (const std::string_view pattern : rule.ids) {
      rules.emplace_back(rule.schema, pattern);
    }
  }
  const std::array<std::string_view, 2> textTables{"localization", "text"};
  const std::array<std::string_view, 2> keywords{AssetReferenceKeyword, EntryReferenceKeyword};
  std::size_t checked = 0;
  std::size_t misspeltChecked = 0;
  for (const auto& entry : std::filesystem::recursive_directory_iterator{pack}) {
    const std::string relative = entry.path().lexically_relative(pack).generic_string();
    if (entry.path().extension() != ".yaml" || relative == "pack.yaml") {
      continue;
    }
    const auto id = dwe::assets::assetIdOfFile(relative);
    REQUIRE_MESSAGE(id.has_value(), relative);
    std::set<std::string> schemas;
    for (const auto& [schema, pattern] : rules) {
      if (dwe::assets::matchesIdPattern(pattern, *id)) {
        schemas.insert(schema);
      }
    }
    CHECK_MESSAGE(schemas.size() == 1, relative, " matches ", schemas.size(), " schemas");
    if (schemas.size() != 1) {
      continue;
    }
    const std::string& name = *schemas.begin();
    const auto schemaText =
        dwe::core::parseYaml(readText(std::format("{}/{}.schema.json", DWE_SCHEMA_DIR, name)));
    REQUIRE_MESSAGE(schemaText.has_value(), name);
    const auto schema = dwe::core::JsonSchema::compile(*schemaText, keywords);
    REQUIRE_MESSAGE(schema.has_value(), name, ": ", errorOf(schema));
    const std::string text = readText(entry.path().string());
    const auto document = dwe::core::parseYaml(text);
    REQUIRE_MESSAGE(document.has_value(), relative);
    std::string found;
    for (const auto& problem : schema->check(*document).problems) {
      found +=
          std::format("\n{}:{}: {}: {}", relative, problem.line, problem.path, problem.message);
    }
    CHECK_MESSAGE(found.empty(), found);
    ++checked;
    if (std::ranges::contains(textTables, name)) {
      continue;
    }
    // The first key misspelt, added at the end of the document.
    REQUIRE_MESSAGE(document->isMapping(), relative);
    REQUIRE_MESSAGE(!document->entries().empty(), relative);
    const std::string misspelt = document->entries().front().key + "s";
    const auto typo = dwe::core::parseYaml(std::format("{}\n{}: 1\n", text, misspelt));
    REQUIRE_MESSAGE(typo.has_value(), relative);
    const auto refused = schema->check(*typo).problems;
    CHECK_MESSAGE(std::ranges::any_of(refused,
                                      [&](const dwe::core::SchemaProblem& problem) {
                                        return problem.message.contains(
                                            std::format("the key '{}' is not allowed", misspelt));
                                      }),
                  relative, ": the schema ", name, " takes the misspelt key '", misspelt, "'");
    ++misspeltChecked;
  }
  CHECK(checked > 100);
  CHECK(misspeltChecked > 50);
  MESSAGE(checked, " documents of the game pack checked, ", misspeltChecked,
          " with a misspelt key");
}

TEST_CASE("a misspelt key deep in a document of the game pack is refused where it is") {
  const auto schemaText =
      dwe::core::parseYaml(readText(std::format("{}/ruleset_curling.schema.json", DWE_SCHEMA_DIR)));
  REQUIRE(schemaText.has_value());
  const std::array<std::string_view, 2> keywords{AssetReferenceKeyword, EntryReferenceKeyword};
  const auto schema = dwe::core::JsonSchema::compile(*schemaText, keywords);
  REQUIRE_MESSAGE(schema.has_value(), errorOf(schema));
  std::string text = readText(std::format("{}/rules/original/curling.yaml", DWE_GAME_PACK));
  const auto read = dwe::core::parseYaml(text);
  REQUIRE(read.has_value());
  CHECK(schema->check(*read).problems.empty());
  // The lit objects of the first ring, misspelt.
  const std::size_t at = text.find("objects: [");
  REQUIRE(at != std::string::npos);
  text.replace(at, std::string_view{"objects"}.size(), "objcets");
  const auto typo = dwe::core::parseYaml(text);
  REQUIRE(typo.has_value());
  const auto problems = schema->check(*typo).problems;
  REQUIRE(problems.size() == 1);
  CHECK(problems[0].path == "$.rings[0]");
  CHECK(problems[0].message == "the key 'objcets' is not allowed");
}

// Runs only when DWE_CONTENT names a content folder (packages/tooling/dev.sh mounts it).
TEST_CASE(
    "the user's disc, extracted: the example mod passes dwx validate over the base and the game pack") {
  const std::optional<std::filesystem::path> content = dwe::test_support::userContent();
  if (!content) {
    MESSAGE("DWE_CONTENT is not set: skipping the example mod's validation");
    return;
  }
  const dwe::assets::DiskFileSystem disk;
  const std::array<std::filesystem::path, 2> with{*content / "base", DWE_GAME_PACK};
  const auto report = validatePacks(disk, DWE_EXAMPLE_MOD, DWE_SCHEMA_DIR, with);
  REQUIRE_MESSAGE(report.has_value(), errorOf(report));
  CHECK_MESSAGE(report->problems.empty(), textOf(*report));
  // Every model of the base against its contract, and the mod's new one against its own.
  std::size_t baseContracts = 0;
  for (const auto& species : std::filesystem::directory_iterator{*content / "base" / "digimon"}) {
    baseContracts += std::filesystem::exists(species.path() / "contract.yaml") ? 1 : 0;
  }
  CHECK(baseContracts > 0);
  CHECK(report->contracts == baseContracts + 1);
}

TEST_CASE(
    "the user's disc, extracted: dwx validate finds no problem in the game pack on the extracted base pack") {
  const std::optional<std::filesystem::path> content = dwe::test_support::userContent();
  if (!content) {
    MESSAGE("DWE_CONTENT is not set: skipping the test on extracted content");
    return;
  }
  const std::array<std::filesystem::path, 1> with{*content / "base"};
  const auto report = validatePacks(dwe::assets::DiskFileSystem{}, DWE_GAME_PACK, DWE_SCHEMA_DIR,
                                    with, dwe::assets::PackOrigin::Engine);
  REQUIRE_MESSAGE(report.has_value(), errorOf(report));
  CHECK(report->packs == 2);
  CHECK_MESSAGE(report->problems.empty(), textOf(*report));
  MESSAGE(report->documents, " documents, ", report->assets, " assets, ", report->references,
          " references");
}

// Runs only when DWE_CONTENT names a content folder (packages/tooling/dev.sh mounts it).
TEST_CASE(
    "the user's disc, extracted: a mod with copies of every original map's data passes dwx validate") {
  const std::optional<std::filesystem::path> content = dwe::test_support::userContent();
  if (!content) {
    MESSAGE("DWE_CONTENT is not set: skipping the copied maps' validation");
    return;
  }
  // A mod that edits the original's maps in place: each map's data copied as it is, as an editor
  // saves it.
  const TempFolder folder;
  folder.write("copies/pack.yaml", R"(id: copies
version: 1.0.0
layer: mods
api: "1.x"
name: Copies
dependencies:
  - id: base
    min_version: 0.1.0
schemas:
  map: ["map/*/data"]
)");
  std::size_t copied = 0;
  for (const auto& map : std::filesystem::directory_iterator{*content / "base" / "map"}) {
    const std::filesystem::path data = map.path() / "data.yaml";
    if (!std::filesystem::exists(data)) {
      continue;
    }
    const std::filesystem::path target = folder.path() / "copies" / "map" / map.path().filename();
    std::filesystem::create_directories(target);
    std::filesystem::copy_file(data, target / "data.yaml");
    ++copied;
  }
  REQUIRE(copied > 0);
  const std::array<std::filesystem::path, 1> with{*content / "base"};
  const auto report =
      validatePacks(dwe::assets::DiskFileSystem{}, folder.path() / "copies", DWE_SCHEMA_DIR, with);
  REQUIRE_MESSAGE(report.has_value(), errorOf(report));
  CHECK_MESSAGE(report->problems.empty(), textOf(*report));
  // Every copy was checked against the map schema, and so had its warps resolved as a mod's.
  CHECK(report->documents >= copied);
  MESSAGE(copied, " maps copied, ", report->documents, " documents, ", report->problems.size(),
          " problems");
}
