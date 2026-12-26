#include <FileSystem.hpp>
#include <ImagePng.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

#include "ValidationFixtures.hpp"
#include "map_documents.hpp"
#include "validate.hpp"

using namespace dwe::dwx;
using namespace dwe::dwx::testing;

namespace {

// A picture `scale` times the size of the fixture's map (3 x 2 tiles), `wider` pixels wider.
void addTownPng(MemoryFileSystem& files, const std::filesystem::path& file, std::uint32_t scale,
                std::uint32_t wider = 0) {
  const std::uint32_t width = (384 * scale) + wider;
  const std::uint32_t height = 256 * scale;
  const std::vector<std::uint8_t> indices(std::size_t{width} * height, 1);
  const std::array<dwe::formats::image::Rgba8, 2> palette{{{}, {.r = 200, .a = 255}}};
  const auto png = dwe::formats::image::encodePngIndexed(width, height, indices, palette);
  REQUIRE(png.has_value());
  files.addFile(file, *png);
}

} // namespace

TEST_CASE("dwx validate reports a map of the evolution rules that is no map of data/maps") {
  // The game pack's evolution section, whose special rule asks for mayo02, over a base whose maps
  // lack it.
  MemoryFileSystem files;
  addSchemas(files);
  addBasePack(files);
  files.addFile("content/schemas/ruleset_evolution.schema.json",
                readText(std::format("{}/ruleset_evolution.schema.json", DWE_SCHEMA_DIR)));
  files.addFile("packs/my_mod/pack.yaml", R"(id: my_mod
version: 1.0.0
layer: mods
api: "1.x"
name: My mod
schemas:
  ruleset_evolution: ["rules/*/evolution"]
)");
  const std::string section =
      readText(std::format("{}/rules/original/evolution.yaml", DWE_GAME_PACK));
  REQUIRE(section.contains("map: { equals: mayo02 }"));
  const auto problems = [&](std::string_view map) {
    std::string text = section;
    const std::string_view rule = "equals: mayo02";
    text.replace(text.find(rule), rule.size(), std::format("equals: {}", map));
    files.addFile("packs/my_mod/rules/original/evolution.yaml", text);
    return textOf(validateOverBase(files, "packs/my_mod"));
  };
  CHECK(problems("mayo02").contains("'mayo02' is no entry of data/maps"));
  CHECK_FALSE(problems("twna01").contains("is no entry of data/maps"));
}

namespace {

// A map as a Windows editor saves it: CRLF line ends and the warp items indented.
std::string asWindowsEditorSaves(std::string_view unix) {
  std::string windows;
  bool inWarps = false;
  for (const auto line : std::views::split(unix, '\n')) {
    const std::string_view text{line.begin(), line.end()};
    if (!text.empty() && text.front() != ' ' && text.front() != '-') {
      inWarps = text == "warps:";
    } else if (inWarps && !text.empty()) {
      windows += "  ";
    }
    windows += text;
    windows += "\r\n";
  }
  return windows;
}

} // namespace

TEST_CASE(
    "dwx validate names a mod map's dead warp, with the hint that an editor may have dropped its id") {
  MemoryFileSystem files;
  addSchemas(files);
  addBasePack(files);
  files.addFile("packs/my_mod/pack.yaml", R"(id: my_mod
version: 1.0.0
layer: mods
api: "1.x"
name: My mod
dependencies:
  - id: base
    min_version: 1.0.0
schemas:
  map: ["map/*/*/data"]
)");
  files.addFile("packs/my_mod/data/maps.yaml", MeadowMapsTable);
  addMeadowBackground(files);
  const std::string_view fixtureExit = "  target_map: 118\n  target_map_id: \"room08\"\n";
  const auto withExit = [&](std::string_view exit) {
    std::string map = dwe::assets::testing::fixtureMap();
    map.replace(map.find(fixtureExit), fixtureExit.size(), exit);
    files.addFile("packs/my_mod/map/my_mod/meadow/data.yaml", map);
    return textOf(validateOverBase(files, "packs/my_mod"));
  };
  // The editor's shape: target_map -1 and no id, though the collision has the exit's trigger.
  const std::string dead = withExit("  target_map: -1\n  target_map_id: null\n");
  CHECK(dead.contains("map 'my_mod:meadow', exit 0"));
  CHECK(dead.contains("may have dropped target_map_id"));
  // The problem is at the line of the exit's item.
  const std::string map = dwe::assets::testing::fixtureMap();
  const auto exitLine =
      std::ranges::count(std::string_view{map}.substr(0, map.find("- exit: 0\n")), '\n') + 1;
  CHECK(dead.contains(std::format("meadow/data.yaml:{}:0: ", exitLine)));
  // As a Windows editor saves it, with CRLF line ends and the items indented: the same line.
  {
    std::string unix = dwe::assets::testing::fixtureMap();
    unix.replace(unix.find(fixtureExit), fixtureExit.size(),
                 "  target_map: -1\n  target_map_id: null\n");
    files.addFile("packs/my_mod/map/my_mod/meadow/data.yaml", asWindowsEditorSaves(unix));
    const std::array<std::filesystem::path, 1> bases{"content/base"};
    const auto crlf = validatePacks(files, "packs/my_mod", "content/schemas", bases);
    REQUIRE_MESSAGE(crlf.has_value(), errorOf(crlf));
    CHECK_MESSAGE(textOf(*crlf).contains(std::format("meadow/data.yaml:{}:0: ", exitLine)),
                  textOf(*crlf));
  }
  // An id of no map next to an index of the original leads there, but the id is reported.
  CHECK(withExit("  target_map: 118\n  target_map_id: \"my_mod:nowhere\"\n")
            .contains("'my_mod:nowhere' is no map"));
  // By id alone, even to the mod's own map, or by the original's index alone, the warp leads
  // somewhere.
  CHECK(withExit("  target_map: -1\n  target_map_id: \"my_mod:meadow\"\n").empty());
  CHECK(withExit("  target_map: 118\n  target_map_id: null\n").empty());
  CHECK(
      withExit("  target_map: 104\n  target_map_id: \"room08\"\n").contains("name different maps"));
  // Whose figures it shares, as the engine checks it.
  files.addFile("packs/my_mod/map/my_mod/meadow/data.yaml",
                dwe::assets::testing::fixtureMap() + "figures_of: town\n");
  CHECK(textOf(validateOverBase(files, "packs/my_mod")).contains("a map of another pack"));
}

TEST_CASE("dwx validate checks a mod's map patch as the game applies it, at the patch's lines") {
  MemoryFileSystem files;
  addSchemas(files);
  addBasePack(files);
  files.addFile("content/schemas/map_patch.schema.json",
                R"({"type": "object", "properties": {"warps": {"type": "array"}}})");
  files.addFile("packs/my_mod/pack.yaml", R"(id: my_mod
version: 1.0.0
layer: mods
api: "1.x"
name: My mod
dependencies:
  - id: base
    min_version: 1.0.0
schemas:
  map_patch: ["map/*/patch"]
)");
  const auto withPatch = [&](std::string_view patch) {
    files.addFile("packs/my_mod/map/town/patch.yaml", patch);
    return textOf(validateOverBase(files, "packs/my_mod"));
  };
  CHECK(withPatch("warps:\n- {exit: 0, target_exit: 1}\n").empty());
  // The editor's dead warp, made by the patch: reported at the patch's change, not the data.
  const std::string dead =
      withPatch("# exit 0\nwarps:\n- exit: 0\n  target_map: -1\n  target_map_id: null\n");
  CHECK_MESSAGE(dead.contains("packs/my_mod/map/town/patch.yaml:3:0: map 'town', exit 0"), dead);
  CHECK_FALSE(dead.contains("data.yaml"));
  // An exit the map does not have: the map does not load.
  const std::string missing = withPatch("warps:\n- {exit: 12, target_exit: 1}\n");
  CHECK_MESSAGE(missing.contains("cannot load map/town/data"), missing);
  CHECK_MESSAGE(missing.contains("no 'warps' with 'exit' 12"), missing);
  // Against its schema.
  CHECK(withPatch("warps: 3\n").contains("patch.yaml:1:"));
}

TEST_CASE(
    "dwx validate wants a map art pack to be whole maps of the right size and only pictures") {
  MemoryFileSystem files;
  addSchemas(files);
  addBasePack(files);
  addTownPng(files, "content/base/map/town/background_day.png", 1);
  addTownPng(files, "content/base/map/town/background_night.png", 1);
  files.addFile("packs/art/pack.yaml", R"(id: art
version: 1.0.0
layer: mods
api: "1.x"
name: Art
style: map_art
dependencies:
  - id: base
    min_version: 1.0.0
)");
  const auto problems = [&] { return textOf(validateOverBase(files, "packs/art")); };
  addTownPng(files, "packs/art/map/town/background_day.png", 2);
  CHECK(problems().contains("map town has no renewed map/town/background_night"));
  addTownPng(files, "packs/art/map/town/background_night.png", 2);
  addTownPng(files, "packs/art/style/map_art/retail.png", 1);
  CHECK_MESSAGE(problems().empty(), problems());
  addTownPng(files, "packs/art/map/town/background_night.png", 4);
  CHECK(problems().contains("map town: its backgrounds have different scales"));
  addTownPng(files, "packs/art/map/town/background_night.png", 2, 8);
  CHECK(problems().contains("but map town is"));
  files.addFile("packs/art/map/town/data.yaml", dwe::assets::testing::fixtureMap());
  CHECK(problems().contains(
      "packs/art/map/town/data.yaml: a map art pack holds only the maps' backgrounds"));
}

TEST_CASE("dwx validate takes a map art pack's models that load and stand for one of the game") {
  MemoryFileSystem files;
  addSchemas(files);
  addBasePack(files);
  files.addFile("content/base/model/room/box.glb", dwe::dwx::testing::clipModel(4));
  files.addFile("packs/art/pack.yaml", R"(id: art
version: 1.0.0
layer: mods
api: "1.x"
name: Art
style: map_art
dependencies:
  - id: base
    min_version: 1.0.0
)");
  const auto with = [&](std::string_view path, const std::vector<std::byte>& model) {
    files.addFile(std::filesystem::path{path}, model);
    return validateOverBase(files, "packs/art");
  };
  const auto good = with("packs/art/model/room/box.glb", dwe::dwx::testing::clipModel(4));
  CHECK_MESSAGE(textOf(good).empty(), textOf(good));
  CHECK(good.warnings.empty());

  dwe::assets::testing::GlbBuilder jointed;
  const auto posed = with("packs/art/model/room/box.glb",
                          jointed.build(R"({"nodes":[{"name":"lid"}],"skins":[{"joints":[0]}]})"));
  CHECK_MESSAGE(textOf(posed).empty(), textOf(posed));
  REQUIRE(posed.warnings.size() == 1);
  CHECK(posed.warnings[0].message.contains("1 joints, but the game's has 0"));

  CHECK(textOf(with("packs/art/model/room/box.glb", {std::byte{1}}))
            .contains("packs/art/model/room/box.glb: cannot be read"));
  (void)with("packs/art/model/room/box.glb", dwe::dwx::testing::clipModel(4));
  CHECK(textOf(with("packs/art/model/room/chair.glb", dwe::dwx::testing::clipModel(4)))
            .contains("the game has no model model/room/chair"));
}

TEST_CASE("dwx validate opens the layers of a map art pack and tells the sprites they leave out") {
  MemoryFileSystem files;
  addSchemas(files);
  addBasePack(files);
  files.addFile("content/base/map/town/data.yaml", dwe::assets::testing::fixtureMap(R"({
  sprites: [{tex_x: 0, tex_y: 0, width: 8, height: 8, position: {x: 0, y: 0, z: 0}, clut: -1, transparency: 4}],
  instances: [
    {frames: [{sprite: 0, time: 1}], x: 1, y: 2, flag: 0},
    {frames: [{sprite: 0, time: 1}, {sprite: -2, time: 1}], x: 30, y: 40, flag: 0},
    {frames: [{sprite: 0, time: 1}], x: 5, y: 6, flag: 1},
    {frames: [{sprite: 0, time: 1}], x: 7, y: 8, flag: 1}]})"));
  files.addFile("packs/art/pack.yaml", R"(id: art
version: 1.0.0
layer: mods
api: "1.x"
name: Art
style: map_art
dependencies:
  - id: base
    min_version: 1.0.0
)");
  const auto validate = [&](std::string_view more) {
    files.addFile("packs/art/map/town/layers.yaml",
                  std::format("hours: {{day: {{picture: day}}}}\ncover: {{picture: day, near: 1, "
                              "far: 9}}\n{}",
                              more));
    return validateOverBase(files, "packs/art");
  };
  CHECK(textOf(validate("")).contains("day"));
  addTownPng(files, "packs/art/map/town/layers/day.png", 2);
  const auto report = validate("");
  CHECK_MESSAGE(textOf(report).empty(), textOf(report));
  REQUIRE(report.warnings.size() == 1);
  CHECK_MESSAGE(
      report.warnings[0].message.contains(
          "leaves out 1 still sprites; 1 at 30,40 (2 frames); 2 at 5,6 (hidden at first)"),
      report.warnings[0].message);
  const auto kept =
      validate("keeps: [1, 0]\npieces: [{picture: day, box: [0, 0, 9, 9], depth: 9, object: 2}]\n");
  REQUIRE(kept.warnings.size() == 1);
  CHECK(kept.warnings[0].message.contains("0 still sprites; 3 at 7,8 (hidden at first)"));
  const auto unlit = validate("lights: [{id: one, picture: day, apart: true, on: false}, "
                              "{id: two, picture: day, apart: true}]\n");
  REQUIRE(unlit.warnings.size() == 2);
  CHECK(unlit.warnings[1].message.contains("the light 'one' is apart"));
  CHECK(textOf(validate("keeps: [4]\n")).contains("the sprite 4, and the map has 4"));
  files.addFile("packs/art/map/nowhere/layers.yaml", "hours: {day: {picture: day}}\n");
  CHECK(textOf(validate("")).contains("the layers of no map"));
}

TEST_CASE("dwx validate reports a map's spawn whose species is not installed") {
  MemoryFileSystem files;
  addSchemas(files);
  files.addFile("content/schemas/map.schema.json",
                readText(std::format("{}/map.schema.json", DWE_SCHEMA_DIR)));
  addBasePack(files);
  files.addFile("packs/my_mod/pack.yaml", R"(id: my_mod
version: 1.0.0
layer: mods
api: "1.x"
name: My mod
dependencies:
  - id: base
    min_version: 1.0.0
schemas:
  map: ["map/*/data"]
)");
  const auto withSpawn = [&](std::string_view species) {
    files.addFile(
        "packs/my_mod/map/town/data.yaml",
        dwe::assets::testing::fixtureMap("null", dwe::assets::testing::fixtureNpc(species)));
    return textOf(validateOverBase(files, "packs/my_mod"));
  };
  CHECK_FALSE(withSpawn("species_a").contains("digimon/species_a/model"));
  const std::string missing = withSpawn("gone");
  CHECK_MESSAGE(missing.contains("digimon/gone/model"), missing);
}
