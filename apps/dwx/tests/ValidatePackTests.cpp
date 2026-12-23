#include <AssetsPak.hpp>
#include <FileSystem.hpp>
#include <PackManifest.hpp>
#include <StandInBasePacks.hpp>
#include <TempFolder.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "ValidationFixtures.hpp"
#include "audio_cooker.hpp"
#include "map_documents.hpp"
#include "media_fixtures.hpp"
#include "validate.hpp"

using namespace dwe::dwx;
using namespace dwe::dwx::testing;
using dwe::test_support::TempFolder;

namespace {

// Memory files whose pack.yaml files can be read only once, as if they were gone after the stack
// was mounted.
class ManifestOnceFileSystem final : public dwe::assets::FileSystem {
public:
  explicit ManifestOnceFileSystem(const MemoryFileSystem& files) : files_(&files) {}

  [[nodiscard]] dwe::core::Result<std::vector<std::string>>
  listFiles(const std::filesystem::path& folder) const override {
    return files_->listFiles(folder);
  }

  [[nodiscard]] dwe::core::Result<std::vector<std::byte>>
  readFile(const std::filesystem::path& file) const override {
    if (file.filename() == "pack.yaml" && !manifestsRead_.insert(file).second) {
      return dwe::core::fail("it is gone");
    }
    return files_->readFile(file);
  }

  [[nodiscard]] dwe::core::Result<std::uint64_t>
  fileSize(const std::filesystem::path& file) const override {
    return files_->fileSize(file);
  }

private:
  const MemoryFileSystem* files_;
  mutable std::set<std::filesystem::path> manifestsRead_;
};

// The report of the base pack of addBasePack: no problem, and every asset, document, reference
// and contract counted.
void checkCleanBaseReport(const dwe::core::Result<ValidationReport>& report) {
  REQUIRE_MESSAGE(report.has_value(), errorOf(report));
  CHECK(textOf(*report).empty());
  CHECK(report->packs == 1);
  CHECK(report->assets == 7);
  CHECK(report->documents == 5); // pack.yaml and the four YAML assets
  CHECK(report->references ==
        4); // the bank, the map, the contract's model and what bank_meta describes
  CHECK(report->contracts == 1);
}

} // namespace

TEST_CASE(
    "a pack whose documents follow their schemas and whose references resolve has no problems") {
  MemoryFileSystem files;
  addSchemas(files);
  addBasePack(files);
  const auto report =
      validatePacks(files, "content/base", "content/schemas", {}, dwe::assets::PackOrigin::Engine);
  checkCleanBaseReport(report);
}

TEST_CASE("dwx validate reports every problem of a stack, sorted") {
  MemoryFileSystem files;
  addSchemas(files);
  addBasePack(files);
  files.addFile("content/broken/pack.yaml", R"(id: broken
version: 1.0.0
layer: mods
api: "1.x"
schemas:
  other: ["notes/*"]
  map: ["sound/hit/bank_meta"]
)");
  files.addFile("content/broken/notes/a.yaml", "a: 1\n");
  files.addFile("content/broken/loose/b.yaml", "b: 2\n");
  files.addFile("content/broken/map/swamp/data.yaml", "name: [swamp\n");
  files.addFile("content/broken/sound/odd/bank_meta.yaml",
                "bank: bank.wav\nmap: nowhere\ncount: many\n");
  files.addFile("content/broken/sound/odd/bank.sf2", dwe::assets::testing::soundFontFile());
  files.addFile("content/broken/sound/lone_meta.yaml", "x: 1\n");
  files.addFile("content/broken/digimon/species_c/model.gltf", skinnedModel(true));
  files.addFile("content/broken/digimon/species_a/contract.yaml",
                "model: model.gltf\njoint_parents: [-1, 0, 0]\nanimations: [walk, run]\n");
  const auto report =
      validatePacks(files, "content", "content/schemas", {}, dwe::assets::PackOrigin::Engine);
  REQUIRE_MESSAGE(report.has_value(), errorOf(report));
  CHECK(report->packs == 2);
  const std::string expected =
      R"(content/base/digimon/species_a/model.gltf: breaks its contract content/broken/digimon/species_a/contract.yaml: it lacks the animations run
content/base/digimon/species_a/model.gltf: breaks its contract content/broken/digimon/species_a/contract.yaml: joint 2 has the parent 1, the contract says 0
content/base/sound/hit/bank_meta.yaml: the rules of several schemas match this document: map (sound/hit/bank_meta), sound (sound/*/bank_meta)
content/broken/digimon/species_c/model.gltf: the model has no contract: digimon/species_c/contract is missing
content/broken/digimon/species_c/model.gltf: the model uses 'skin.png', which names digimon/species_c/skin, which no pack has
content/broken/loose/b.yaml: no schema rule of the packs matches this document
content/broken/map/swamp/data.yaml: the engine cannot load map/swamp/data: line 2, column 1: did not find expected ',' or ']' (while parsing a flow sequence at line 1, column 7)
content/broken/pack.yaml: schema 'other' cannot be used: cannot read 'content/schemas/other.schema.json': it does not exist
content/broken/pack.yaml:1:1: $: the key 'name' is missing
content/broken/sound/lone_meta.yaml: no schema rule of the packs matches this document
content/broken/sound/lone_meta.yaml: the metadata of sound/lone, which no pack has
content/broken/sound/odd/bank_meta.yaml:1:7: $.bank: 'bank.wav' names a .wav file, but sound/odd/bank is content/broken/sound/odd/bank.sf2
content/broken/sound/odd/bank_meta.yaml:2:6: $.map: 'nowhere' names map/nowhere/data, which no pack has
content/broken/sound/odd/bank_meta.yaml:3:8: $.count: expected integer, found string
)";
  CHECK(textOf(*report) == expected);
}

TEST_CASE("a pack in a .pak archive is checked like a folder") {
  MemoryFileSystem files;
  addSchemas(files);
  addBasePack(files);
  const TempFolder folder;
  const std::filesystem::path content = folder.path() / "content";
  std::filesystem::create_directories(content);
  const auto written = dwe::assets::writePak(files, "content/base", content / "base.pak");
  REQUIRE_MESSAGE(written.has_value(), errorOf(written));
  const auto schemas = files.listFiles("content/schemas");
  REQUIRE(schemas.has_value());
  for (const std::string& schema : *schemas) {
    const auto bytes = files.readFile(std::filesystem::path{"content/schemas"} / schema);
    REQUIRE(bytes.has_value());
    folder.write(std::filesystem::path{"content/schemas"} / schema,
                 std::string_view{reinterpret_cast<const char*>(bytes->data()), bytes->size()});
  }
  const dwe::assets::DiskFileSystem disk;
  const auto report =
      validatePacks(disk, content, content / "schemas", {}, dwe::assets::PackOrigin::Engine);
  checkCleanBaseReport(report);
}

TEST_CASE("a reference may name the type that a cooked file was made from") {
  MemoryFileSystem files;
  addSchemas(files);
  addBasePack(files);
  const auto opus = cookAudio(dwe::assets::testing::wavFile(4800), {});
  REQUIRE_MESSAGE(opus.has_value(), errorOf(opus));
  files.addFile("content/base/sound/cooked/bank_meta.yaml",
                "bank: bank.wav\nmap: town\ncount: 1\n");
  files.addFile("content/base/sound/cooked/bank.opus", *opus);
  files.addFile("content/base/sound/odd/bank_meta.yaml", "bank: bank.png\nmap: town\ncount: 1\n");
  files.addFile("content/base/sound/odd/bank.opus", *opus);
  const auto report =
      validatePacks(files, "content/base", "content/schemas", {}, dwe::assets::PackOrigin::Engine);
  REQUIRE_MESSAGE(report.has_value(), errorOf(report));
  // dwx cook makes .opus from .wav, never from .png.
  CHECK(textOf(*report) ==
        "content/base/sound/odd/bank_meta.yaml:1:7: $.bank: 'bank.png' names a .png file, but "
        "sound/odd/bank is content/base/sound/odd/bank.opus\n");
}

TEST_CASE("a manifest that cannot be read for its schema is a problem") {
  MemoryFileSystem files;
  addSchemas(files);
  addBasePack(files);
  const ManifestOnceFileSystem once{files};
  const auto report =
      validatePacks(once, "content/base", "content/schemas", {}, dwe::assets::PackOrigin::Engine);
  REQUIRE_MESSAGE(report.has_value(), errorOf(report));
  CHECK(textOf(*report) == "content/base/pack.yaml: cannot be read: it is gone\n");
  CHECK(report->documents == 4);
}

TEST_CASE("a pack that needs another one is checked with --with") {
  MemoryFileSystem files;
  addSchemas(files);
  addBasePack(files);
  files.addFile("packs/extra/pack.yaml", R"(id: extra
version: 1.0.0
layer: mods
api: "1.x"
name: Extra
dependencies:
  - id: base
    min_version: 1.0.0
)");
  CHECK(errorOf(validatePacks(files, "packs/extra", "content/schemas")).contains("not mounted"));
  const std::array<std::filesystem::path, 1> with{"content/base"};
  const auto report = validatePacks(files, "packs/extra", "content/schemas", with);
  REQUIRE_MESSAGE(report.has_value(), errorOf(report));
  CHECK(textOf(*report).empty());
  CHECK(report->packs == 2);
  // A pack named by --with and by the folder is mounted once.
  const auto twice = validatePacks(files, "content/base", "content/schemas", with,
                                   dwe::assets::PackOrigin::Engine);
  REQUIRE_MESSAGE(twice.has_value(), errorOf(twice));
  CHECK(twice->packs == 1);
}

TEST_CASE("a pack that the game's readers refuse fails validate") {
  MemoryFileSystem files;
  addModOverBase(files);
  // Each file follows its schema, but the game cannot load it.
  files.addFile("packs/mod/model/door/door00.glb", clipModel(0));
  files.addFile("packs/mod/map/town/data.yaml",
                dwe::assets::testing::fixtureMap() + "weather: rain\n");
  std::string missingKey = dwe::assets::testing::fixtureMap();
  const std::string digimonCount = "digimon_count: 1\n";
  missingKey.erase(missingKey.find(digimonCount), digimonCount.size());
  files.addFile("packs/mod/map/swamp/data.yaml", missingKey);
  files.addFile("packs/mod/data/maps.yaml",
                std::string{dwe::assets::testing::FixtureTable} + "weather: []\n");
  const ValidationReport report = validateOverBase(files, "packs/mod");
  const std::string text = textOf(report);
  CHECK(report.problems.size() == 4);
  CHECK(text.contains("packs/mod/data/maps.yaml: the engine cannot load data/maps: "));
  CHECK(text.contains("unknown key 'weather'"));
  CHECK(text.contains("packs/mod/map/swamp/data.yaml: the engine cannot load map/swamp/data: "));
  CHECK(text.contains("'digimon_count'"));
  CHECK(text.contains("packs/mod/map/town/data.yaml: the engine cannot load map/town/data: "));
  CHECK(
      text.contains("packs/mod/model/door/door00.glb: the engine cannot load model/door/door00: "));
  CHECK(text.contains("extras.tickCount must not be 0"));
}

TEST_CASE("dwx validate cannot check a folder without packs") {
  MemoryFileSystem files;
  files.addFile("content/readme.yaml", "a: 1\n");
  CHECK(errorOf(
            validatePacks(files, "content", "content/schemas", {}, dwe::assets::PackOrigin::Engine))
            .contains("has no pack.yaml"));
}

TEST_CASE("the schemas are next to the packs by default") {
  MemoryFileSystem files;
  addBasePack(files);
  CHECK(defaultSchemaFolder(files, "content/base") == "content/schemas");
  CHECK(defaultSchemaFolder(files, "content/base/") == "content/schemas");
  CHECK(defaultSchemaFolder(files, "content") == "content/schemas");
  // The engine's own packs, a folder deeper, take the schemas a folder up when none is next to
  // them.
  files.addFile("content/packs/game/pack.yaml",
                "id: game\nversion: 1.0.0\nlayer: base\nname: Game\n");
  CHECK(defaultSchemaFolder(files, "content/packs/game") == "content/packs/schemas");
  addSchemas(files);
  CHECK(defaultSchemaFolder(files, "content/packs/game") == "content/schemas");
  CHECK(defaultSchemaFolder(files, "content/base") == "content/schemas");
}

TEST_CASE(
    "dwx validate checks a pack as a mod unless told it is the game's: no engine layer, no base rights") {
  MemoryFileSystem files;
  addSchemas(files);
  addBasePack(files);
  files.addFile("packs/fake/pack.yaml", R"(id: fake
version: 1.0.0
layer: base
name: Fake
dependencies:
  - id: base
    min_version: 1.0.0
)");
  files.addFile("packs/fake/data/maps.yaml", "maps:\n- id: meadow\n");
  const std::array<std::filesystem::path, 1> with{"content/base"};
  const std::string_view layerProblem =
      "packs/fake/pack.yaml: pack 'fake' is a mod and declares the base layer, which "
      "only the engine's own packs have: a mod's layer is mods or user\n";
  const std::string_view namespaceProblem = "'fake:<name>'";
  // A mod by default, as dwx validate checks a folder without --engine: the layer and the new entry
  // without the pack's namespace are both refused, as the game refuses them.
  const auto asMod = validatePacks(files, "packs/fake", "content/schemas", with);
  REQUIRE_MESSAGE(asMod.has_value(), errorOf(asMod));
  CHECK(textOf(*asMod).contains(layerProblem));
  CHECK(textOf(*asMod).contains(namespaceProblem));
  // Checked as one of the engine's own packs, the base layer and its rights are its own.
  const auto asEngine =
      validatePacks(files, "packs/fake", "content/schemas", with, dwe::assets::PackOrigin::Engine);
  REQUIRE_MESSAGE(asEngine.has_value(), errorOf(asEngine));
  CHECK_FALSE(textOf(*asEngine).contains(layerProblem));
  CHECK_FALSE(textOf(*asEngine).contains(namespaceProblem));
}

TEST_CASE("dwx validate reads the rulesets with the tables they patch") {
  const TempFolder content;
  content.write("base/pack.yaml", dwe::test_support::StandInBaseManifest);
  for (const std::string_view role : dwe::test_support::OriginalTableRoles) {
    content.write(std::format("base/data/{}.yaml", role), std::format("{}: []\n", role));
  }
  content.write("base/data/evolution.yaml", "requirements: []\nstats_gains: []\npaths: []\n");
  content.write("base/data/moves.yaml",
                "moves:\n- {id: spark, index: 0, name: Spark, distance: 0, power: 10, mp_cost: 1, "
                "iframes: 1, range: 1, special: 0, status: 0, accuracy: 50, status_chance: 0, "
                "unknown_0d: 0, unknown_0e: 0, unknown_0f: 0}\n");
  const auto rulesetProblems = [&](std::string_view move) {
    content.write("mod/pack.yaml", "id: far\nversion: 1.0.0\nlayer: mods\napi: \"1.x\"\n");
    content.write("mod/rules/far/ruleset.yaml",
                  "id: far\nname: Far\nversion: 1.0.0\nextends: original\nsections: []\n"
                  "table_patches: [moves]\n");
    content.write("mod/rules/far/table_patches/moves.yaml",
                  std::format("moves:\n- {{id: {}, power: 99}}\n", move));
    const std::array<std::filesystem::path, 2> with{content.path() / "base", DWE_GAME_PACK};
    const auto report =
        validatePacks(dwe::assets::DiskFileSystem{}, content.path() / "mod", DWE_SCHEMA_DIR, with);
    REQUIRE_MESSAGE(report.has_value(), errorOf(report));
    std::vector<std::string> found;
    for (const ValidationProblem& problem : report->problems) {
      if (problem.message.starts_with("the game cannot play ruleset far:")) {
        found.push_back(problem.message);
      }
    }
    return found;
  };
  CHECK(rulesetProblems("spark").empty());
  const auto unknown = rulesetProblems("no_such_move");
  REQUIRE(unknown.size() == 1);
  CHECK(unknown.front().contains("no_such_move"));
}
