#include <ExeTables.hpp>
#include <MapFile.hpp>
#include <MapYaml.hpp>
#include <MemoryImage.hpp>
#include <TablesYaml.hpp>
#include <TestSkip.hpp>
#include <TfsFile.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "schema_check.hpp"

// Checks against the user's own extracted files, never against anything in the repository. They run
// only when the variables point at the files: DWE_EXE_SAMPLE = the US executable, DWE_MAP_DIR = the
// MAP folder of the disc. Only counts are printed.

namespace exe = dwe::formats::exe;
namespace map = dwe::formats::map;

namespace {

std::optional<std::vector<std::byte>> readRealFile(const std::filesystem::path& path) {
  std::ifstream file{path, std::ios::binary};
  if (!file) {
    return std::nullopt;
  }
  std::vector<char> chars{std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
  std::vector<std::byte> bytes(chars.size());
  std::ranges::transform(chars, bytes.begin(), [](char c) { return static_cast<std::byte>(c); });
  return bytes;
}

const char* environment(const char* name) {
  const char* value = std::getenv(name);
  return value != nullptr && *value != '\0' ? value : nullptr;
}

std::optional<exe::ExecutableTables> readSampleTables() {
  const char* path = environment("DWE_EXE_SAMPLE");
  if (path == nullptr) {
    return std::nullopt;
  }
  const auto file = readRealFile(path).value_or(std::vector<std::byte>{});
  REQUIRE_FALSE(file.empty());
  const auto image = exe::MemoryImage::fromExecutable(file);
  REQUIRE_MESSAGE(image.has_value(), image.error().message);
  const auto layout = exe::findExecutableLayout("us").value_or(exe::ExecutableLayout{});
  auto tables = exe::readExecutableTables(*image, layout);
  REQUIRE_MESSAGE(tables.has_value(), tables.error().message);
  return std::move(*tables);
}

} // namespace

TEST_CASE("real data: every table of the executable is read and matches its schema") {
  const auto tables = readSampleTables();
  if (!tables) {
    dwe::test_support::skipCase("DWE_EXE_SAMPLE is not set");
    return;
  }
  CHECK(tables->digimonData.size() == 180);
  CHECK(tables->mapEntries.size() == 255);
  const exe::TablesYaml yaml = exe::tablesToYaml(*tables);
  std::size_t problems = 0;
  for (const exe::TableDocument& document : yaml.documents) {
    const auto found = dwe::formats::test::checkAgainstSchema(document.document, document.name);
    problems += found.size();
    CHECK_MESSAGE(found.empty(), document.name, ": ",
                  found.empty() ? std::string{} : found.front());
  }
  std::size_t escaped = 0;
  for (const std::string& note : yaml.notes) {
    MESSAGE(note);
    escaped += note.contains("escaped") ? 1 : 0;
  }
  MESSAGE(std::format(
      "{} documents, {} schema problems, {} notes ({} escaped texts, {} references outside their "
      "table)",
      yaml.documents.size(), problems, yaml.notes.size(), escaped, yaml.notes.size() - escaped));
}

namespace {

// What the maps of the disc showed, for the test's message.
struct MapSurvey {
  std::size_t entries = 0;
  std::size_t missing = 0;
  std::size_t maps = 0;
  std::size_t backgrounds = 0;
  std::size_t npcMaps = 0;
  std::size_t flag20 = 0;
  std::size_t singlePaletteWithoutFixedTime = 0;
  std::size_t legendCollision = 0;
  std::size_t inferredMaps = 0;      // whose options the file alone gives
  std::size_t unreadEntityBytes = 0; // without the NPC flag but with bytes after the warps
  std::size_t otherSplit = 0;        // whose record splits the TIMs otherwise than their modes
  std::map<std::size_t, std::size_t> paletteCounts;
};

// The file's own shape gives the record's number of images. The split by TIM mode matches the
// record's except where the game loads a 4-bit TIM with its 8-bit loader; where it matches and the
// file also settles the NPC question, the options worked out from it read the same map.
void checkMapShape(std::span<const std::byte> mapFile, const map::MapFile& file,
                   const exe::MapEntry& entry, MapSurvey& survey) {
  const auto shape = map::readMapFileShape(mapFile);
  REQUIRE_MESSAGE(shape.has_value(), shape.error().message);
  CHECK(shape->imageCount8 + shape->imageCount4 == entry.num8bppImages + entry.num4bppImages);
  const auto inferred = map::inferMapReadOptions(mapFile);
  if (shape->imageCount8 != entry.num8bppImages) {
    ++survey.otherSplit;
  } else if (inferred) {
    const auto reread = map::readMapFile(mapFile, *inferred);
    REQUIRE_MESSAGE(reread.has_value(), reread.error().message);
    CHECK(*reread == file);
    ++survey.inferredMaps;
  } else if ((entry.flags & exe::MapEntryFlags::HasNpcs) == 0) {
    ++survey.unreadEntityBytes;
  }
}

void checkBackgrounds(std::span<const std::byte> tfsFile, const map::MapFile& file,
                      const exe::MapEntry& entry, MapSurvey& survey) {
  const auto tfs = map::readTfsFile(tfsFile);
  REQUIRE_MESSAGE(tfs.has_value(), tfs.error().message);
  const auto images = map::composeBackgrounds(*tfs, file.setup);
  REQUIRE_MESSAGE(images.has_value(), images.error().message);
  survey.backgrounds += images->size();
  ++survey.paletteCounts[tfs->palettes.size()];
  if (tfs->palettes.size() == 1 && (entry.flags & exe::MapEntryFlags::NoTimeOfDay) == 0) {
    ++survey.singlePaletteWithoutFixedTime;
  }
}

void checkMap(const std::filesystem::path& folder, const exe::MapEntry& entry,
              const exe::TableIds& ids, MapSurvey& survey) {
  const auto mapFile = readRealFile(folder / (entry.filename + ".MAP"));
  const auto tfsFile = readRealFile(folder / (entry.filename + ".TFS"));
  if (!mapFile || !tfsFile) {
    ++survey.missing;
    return;
  }
  CAPTURE(entry.filename);
  const auto file =
      map::readMapFile(*mapFile, {.imageCount8 = entry.num8bppImages,
                                  .imageCount4 = entry.num4bppImages,
                                  .hasNpcs = (entry.flags & exe::MapEntryFlags::HasNpcs) != 0});
  REQUIRE_MESSAGE(file.has_value(), file.error().message);
  ++survey.maps;
  checkMapShape(*mapFile, *file, entry, survey);
  survey.npcMaps += file->entities.npcs.empty() ? 0 : 1;
  const auto document = map::mapToYaml(*file, {.maps = ids.maps, .digimon = ids.digimon});
  CHECK(dwe::formats::test::checkAgainstSchema(document, "map").empty());
  survey.legendCollision +=
      document.find("collision")->find("encoding")->text() == "legend" ? 1 : 0;
  checkBackgrounds(*tfsFile, *file, entry, survey);
}

std::string describe(const MapSurvey& survey) {
  std::string histogram;
  for (const auto& [palettes, count] : survey.paletteCounts) {
    histogram += std::format(" {}:{}", palettes, count);
  }
  return std::format(
      "{} entries with a file, {} missing on disc, {} maps read ({} with NPCs, {} with a legend "
      "collision), {} background images, palettes per map{}, {} with flag 0x20, {} single-palette "
      "maps without the fixed-time flag, {} maps whose file alone gives their options, {} without the "
      "NPC flag but with bytes after the warps, {} whose record splits the TIMs otherwise than their modes",
      survey.entries, survey.missing, survey.maps, survey.npcMaps, survey.legendCollision,
      survey.backgrounds, histogram, survey.flag20, survey.singlePaletteWithoutFixedTime,
      survey.inferredMaps, survey.unreadEntityBytes, survey.otherSplit);
}

} // namespace

TEST_CASE("real data: every map and background of the disc is read") {
  const char* mapDir = environment("DWE_MAP_DIR");
  const auto tables = mapDir != nullptr ? readSampleTables() : std::nullopt;
  if (!tables) {
    dwe::test_support::skipCase("DWE_EXE_SAMPLE or DWE_MAP_DIR is not set");
    return;
  }
  const exe::TableIds ids = exe::makeTableIds(*tables);
  MapSurvey survey;
  for (std::size_t id = 0; id < tables->mapEntries.size(); ++id) {
    const exe::MapEntry& entry = tables->mapEntries[id];
    if (entry.filename.empty()) {
      continue;
    }
    ++survey.entries;
    survey.flag20 += (entry.flags & 0x20U) != 0 ? 1 : 0;
    checkMap(std::filesystem::path{mapDir} / std::format("MAP{}", (id / 15) + 1), entry, ids,
             survey);
  }
  MESSAGE(describe(survey));
}
