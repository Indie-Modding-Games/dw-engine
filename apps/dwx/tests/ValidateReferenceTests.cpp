#include <FileSystem.hpp>

#include <doctest/doctest.h>

#include <array>
#include <filesystem>
#include <string>

#include "ValidationFixtures.hpp"
#include "map_documents.hpp"
#include "media_fixtures.hpp"
#include "validate.hpp"

using namespace dwe::dwx;
using namespace dwe::dwx::testing;

TEST_CASE(
    "a mod adds a map by a namespaced id: its entry composes with the base's table and references find it") {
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
  files.addFile("packs/my_mod/data/maps.yaml", R"(maps:
- id: "my_mod:meadow"
  filename: "MEADOW"
  images_8bpp: 0
  images_4bpp: 0
  flags: 64
  sound_id: 0
  fixed_time_of_day: true
  has_npcs: false
  doors: null
  toilet: null
  loading_name: 0
)");
  files.addFile("packs/my_mod/map/my_mod/meadow/data.yaml", dwe::assets::testing::fixtureMap());
  addMeadowBackground(files);
  files.addFile("packs/my_mod/sound/meadow/bank_meta.yaml",
                "bank: bank.sf2\nmap: my_mod:meadow\ncount: 1\n");
  files.addFile("packs/my_mod/sound/meadow/bank.sf2", dwe::assets::testing::soundFontFile());
  const std::array<std::filesystem::path, 1> with{"content/base"};
  const auto report = validatePacks(files, "packs/my_mod", "content/schemas", with);
  REQUIRE_MESSAGE(report.has_value(), errorOf(report));
  CHECK(textOf(*report).empty());

  // A new entry without the pack's namespace is refused, as the game refuses it.
  files.addFile("packs/my_mod/data/maps.yaml", "maps:\n- id: meadow\n");
  const auto unnamed = validatePacks(files, "packs/my_mod", "content/schemas", with);
  REQUIRE_MESSAGE(unnamed.has_value(), errorOf(unnamed));
  CHECK(textOf(*unnamed).contains("'my_mod:<name>'"));
}

TEST_CASE(
    "an id a schema says names a table's entry must be one, in the table as the packs compose it") {
  MemoryFileSystem files;
  addSchemas(files);
  addBasePack(files);
  files.addFile("content/schemas/trips.schema.json", R"({
        "type": "object",
        "properties": {
            "stops": {"type": "array", "items": {"type": "string", "entryReference": "data/maps"}},
            "rooms": {"type": "array", "items": {"type": "string", "entryReference": "data/rooms"}}}})");
  files.addFile("packs/my_mod/pack.yaml", R"(id: my_mod
version: 1.0.0
layer: mods
api: "1.x"
name: My mod
schemas:
  map: ["map/*/*/data"]
  trips: ["rules/trips"]
)");
  files.addFile("packs/my_mod/data/maps.yaml",
                "maps:\n- id: \"my_mod:meadow\"\n  filename: \"MEADOW\"\n  images_8bpp: 0\n"
                "  images_4bpp: 0\n  flags: 64\n  sound_id: 0\n  fixed_time_of_day: true\n"
                "  has_npcs: false\n  doors: null\n  toilet: null\n  loading_name: 0\n");
  files.addFile("packs/my_mod/map/my_mod/meadow/data.yaml", dwe::assets::testing::fixtureMap());
  addMeadowBackground(files);
  files.addFile("packs/my_mod/rules/trips.yaml", "stops: [twna01, \"my_mod:meadow\"]\n");
  const std::array<std::filesystem::path, 1> with{"content/base"};
  const auto report = validatePacks(files, "packs/my_mod", "content/schemas", with);
  REQUIRE_MESSAGE(report.has_value(), errorOf(report));
  CHECK_MESSAGE(textOf(*report).empty(), textOf(*report));

  files.addFile("packs/my_mod/rules/trips.yaml",
                "stops: [twna01, \"my_mod:swamp\"]\nrooms: [hall]\n");
  const auto unknown = validatePacks(files, "packs/my_mod", "content/schemas", with);
  REQUIRE_MESSAGE(unknown.has_value(), errorOf(unknown));
  const std::string text = textOf(*unknown);
  CHECK(text.contains("rules/trips.yaml:1:"));
  CHECK(text.contains("'my_mod:swamp' is no entry of data/maps"));
  CHECK(text.contains("entryReference 'data/rooms' is no content table"));
  CHECK_FALSE(text.contains("twna01"));
}
