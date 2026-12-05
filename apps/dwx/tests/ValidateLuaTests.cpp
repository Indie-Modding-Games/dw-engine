#include <AssetsLuaApi.hpp>
#include <FileSystem.hpp>
#include <PackManifest.hpp>

#include <doctest/doctest.h>

#include <array>
#include <filesystem>
#include <format>
#include <string>
#include <string_view>

#include "ValidationFixtures.hpp"
#include "validate.hpp"

using namespace dwe::dwx;
using namespace dwe::dwx::testing;

TEST_CASE("dwx validate checks the Lua API a pack asks for as the game does") {
  MemoryFileSystem files;
  addSchemas(files);
  addBasePack(files);
  const auto validateWithApi = [&files](std::string_view api) {
    files.addFile("packs/extra/pack.yaml", std::format(R"(id: extra
version: 1.0.0
layer: mods
name: Extra
api: "{}"
dependencies:
  - id: base
    min_version: 1.0.0
)",
                                                       api));
    const std::array<std::filesystem::path, 1> with{"content/base"};
    return validatePacks(files, "packs/extra", "content/schemas", with);
  };
  for (const std::string_view supported : {"1.x", "1.0"}) {
    CAPTURE(supported);
    const auto report = validateWithApi(supported);
    REQUIRE_MESSAGE(report.has_value(), errorOf(report));
    CHECK(textOf(*report).empty());
  }
  // The manifest reader refuses the grammar, so the pack does not mount.
  CHECK(errorOf(validateWithApi("one")).contains("api 'one' is not MAJOR.x or MAJOR.MINOR"));
  for (const std::string_view unsupported : {"2.x", "1.99"}) {
    CAPTURE(unsupported);
    const auto report = validateWithApi(unsupported);
    REQUIRE_MESSAGE(report.has_value(), errorOf(report));
    CHECK(
        textOf(*report) ==
        std::format(
            "packs/extra/pack.yaml: pack 'extra': the scripts need the Lua API {}, and this engine has {}\n",
            unsupported, dwe::assets::formatVersion(dwe::assets::SupportedLuaApi)));
  }
}

TEST_CASE("dwx validate compiles every Lua file of a pack and names the one that does not") {
  MemoryFileSystem files;
  addSchemas(files);
  addBasePack(files);
  files.addFile("packs/mod/pack.yaml", R"(id: mod
version: 1.0.0
layer: mods
api: "1.x"
name: Mod
dependencies:
  - id: base
    min_version: 1.0.0
)");
  files.addFile("packs/mod/story/900.lua",
                "local story <const> = story\nreturn { script = 900, sections = {} }\n");
  files.addFile("packs/mod/story/901.lua", "return { script = 901, sections = {\n");
  const std::array<std::filesystem::path, 1> with{"content/base"};
  const auto report = validatePacks(files, "packs/mod", "content/schemas", with);
  REQUIRE_MESSAGE(report.has_value(), errorOf(report));
  const std::string text = textOf(*report);
  CHECK_MESSAGE(report->problems.size() == 1, text);
  CHECK(text.contains("packs/mod/story/901.lua: the Lua does not compile: story/901:"));
}

TEST_CASE("a player's walk aimed closer than half a step to its cell's edge may never end") {
  // The point of the steps' transport walk in the original's script 162, 7 units inside its cell.
  const auto run = walkTargetTooClose(1507, -2574, true);
  REQUIRE(run.has_value());
  CHECK(run->margin == 7);
  CHECK(run->needed == 26);
  CHECK(run->centreX == 1550);
  CHECK(run->centreZ == -2550);
  CHECK(walkTargetTooClose(1507, -2574, false).has_value());
  CHECK_FALSE(walkTargetTooClose(1550, -2550, true).has_value());
  CHECK_FALSE(walkTargetTooClose(1520, -2574, false).has_value());
  CHECK(walkTargetTooClose(1520, -2574, true).has_value());
  // The cells next to 0 are 99 units wide (getModelTile truncates).
  CHECK(walkTargetTooClose(-5, 50, false).has_value());
  CHECK_FALSE(walkTargetTooClose(-50, -50, true).has_value());
}

TEST_CASE("dwx validate warns about a mod's walk of the player to a cell's edge, not the base's") {
  MemoryFileSystem files;
  addSchemas(files);
  addBasePack(files);
  files.addFile("packs/mod/pack.yaml", R"(id: mod
version: 1.0.0
layer: mods
api: "1.x"
name: Mod
dependencies:
  - id: base
    min_version: 1.0.0
)");
  files.addFile(
      "packs/mod/story/900.lua",
      "local story <const> = story\nreturn { script = 900, sections = { [1] = function()\n"
      "  story.entity_walk_to(PLAYER, 1507, -2574, 1, 0)\n"
      "  story.entity_walk_to(PLAYER, 1550, -2550, 1, 0)\n"
      "end } }\n");
  const std::array<std::filesystem::path, 1> with{"content/base"};
  const auto report = validatePacks(files, "packs/mod", "content/schemas", with);
  REQUIRE_MESSAGE(report.has_value(), errorOf(report));
  CHECK_MESSAGE(report->problems.empty(), textOf(*report));
  REQUIRE(report->warnings.size() == 1);
  CHECK(report->warnings.front().file == "packs/mod/story/900.lua");
  CHECK(report->warnings.front().line == 3);
  CHECK(report->warnings.front().message.contains("(1507, -2574), 7 units"));
}

TEST_CASE(
    "dwx validate wants the API of a mod with Lua and lets a mod of data only go without it") {
  MemoryFileSystem files;
  addSchemas(files);
  addBasePack(files);
  constexpr std::string_view Manifest = R"(id: mod
version: 1.0.0
layer: mods
name: Mod
dependencies:
  - id: base
    min_version: 1.0.0
)";
  files.addFile("packs/mod/pack.yaml", std::string{Manifest});
  const std::array<std::filesystem::path, 1> with{"content/base"};
  const auto dataOnly = validatePacks(files, "packs/mod", "content/schemas", with);
  REQUIRE_MESSAGE(dataOnly.has_value(), errorOf(dataOnly));
  CHECK_MESSAGE(dataOnly->problems.empty(), textOf(*dataOnly));

  files.addFile("packs/mod/story/900.lua",
                "local story <const> = story\nreturn { script = 900, sections = {} }\n");
  const auto scripted = validatePacks(files, "packs/mod", "content/schemas", with);
  REQUIRE_MESSAGE(scripted.has_value(), errorOf(scripted));
  CHECK(textOf(*scripted).contains("pack 'mod' is in the mods layer and declares no api"));
}
