#include <FileSystem.hpp>
#include <TextTable.hpp>

#include <doctest/doctest.h>

#include <array>
#include <filesystem>
#include <format>
#include <string>

#include "ValidationFixtures.hpp"
#include "validate.hpp"

using namespace dwe::dwx;
using namespace dwe::dwx::testing;

namespace {

// The translation pack at packs/es over the base pack, which must be checked.
ValidationReport validateSpanishPack(const MemoryFileSystem& files) {
  const std::array<std::filesystem::path, 1> with{"content/base"};
  const auto report = validatePacks(files, "packs/es", "content/schemas", with);
  REQUIRE_MESSAGE(report.has_value(), errorOf(report));
  return *report;
}

} // namespace

TEST_CASE("dwx validate checks every language against English") {
  MemoryFileSystem files;
  addSchemas(files);
  addBasePack(files);
  files.addFile("content/base/text/en/main.yaml",
                "map_names.0001: File City\nmove_names.0000: \"{color:2}Fire\"\n");
  files.addFile("packs/es/pack.yaml", R"(id: es
version: 1.0.0
layer: mods
api: "1.x"
name: Spanish
dependencies:
  - id: base
    min_version: 1.0.0
)");
  // A partial translation of the original's text is fine; a key English lacks and other
  // placeholders are not.
  files.addFile("packs/es/text/es/main.yaml",
                "map_names.0001: Ciudad Archivo\nmap_names.0002: Extra\n"
                "move_names.0000: Fuego\n");
  files.addFile("packs/es/localization/en/menu.yaml", "title: Pause\nquit: Quit\n");
  files.addFile("packs/es/localization/es/menu.yaml", "title: \"{name}\"\n");
  const ValidationReport report = validateSpanishPack(files);
  const std::string text = textOf(report);
  MESSAGE(text);
  CHECK(report.problems.size() == 4);
  CHECK(text.contains(
      "packs/es/text/es/main.yaml: the translation text/es/main has the key main.map_names.0002"));
  CHECK(text.contains(
      "has the key main.move_names.0000 with the placeholders {}, where en has {color:2}"));
  CHECK(text.contains(
      "packs/es/localization/es/menu.yaml: the translation localization/es/menu misses the key "
      "menu.quit"));
  CHECK(text.contains("has the key menu.title with the placeholders {name}, where en has {}"));
}

TEST_CASE("dwx validate reads a translation's lock and finds what changed in English since") {
  MemoryFileSystem files;
  addSchemas(files);
  addBasePack(files);
  files.addFile("content/base/text/en/main.yaml",
                "map_names.0001: File City\nmap_names.0002: Native Forest\n"
                "move_names.0000: Fire\nmove_names.0001: Spit Fire\n");
  files.addFile("packs/es/pack.yaml", R"(id: es
version: 1.0.0
layer: mods
api: "1.x"
name: Spanish
dependencies:
  - id: base
    min_version: 1.0.0
)");
  files.addFile("packs/es/text/es/main.yaml",
                "map_names.0001: Ciudad Archivo\nmap_names.0002: Bosque Nativo\n"
                "move_names.0001: Spit Fire\n");
  files.addFile(
      "packs/es/text/es/.sources.lock",
      std::format(
          "sources:\n  main.map_names.0001: {}\n  main.map_names.0002: {}\n"
          "  main.nothing.0000: {}\nkept_english: [main.move_names.0000, main.move_names.0001]\n",
          dwe::assets::sourceHash("File City"), dwe::assets::sourceHash("Native forest"),
          dwe::assets::sourceHash("x")));
  const ValidationReport report = validateSpanishPack(files);
  const std::string text = textOf(report);
  MESSAGE(text);
  CHECK(report.problems.size() == 3);
  CHECK(text.contains(
      std::format("packs/es/text/es/.sources.lock: main.map_names.0002 was translated from another "
                  "English text: check it and write the new hash, {}",
                  dwe::assets::sourceHash("Native Forest"))));
  CHECK(text.contains("main.move_names.0001 is kept as it is, but the translation has it"));
  CHECK(text.contains("names main.nothing.0000, which the English text does not have"));
}
