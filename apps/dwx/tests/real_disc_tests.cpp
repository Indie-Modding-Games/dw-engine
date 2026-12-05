// Runs only when DWE_DISC names the user's disc image (packages/tooling/dev.sh mounts it); the CI
// never has one.

#include <CoreYaml.hpp>
#include <DiscImage.hpp>
#include <DiscIso9660.hpp>
#include <FileSystem.hpp>
#include <TempFolder.hpp>
#include <TestSupportUserAssets.hpp>
#include <TextTable.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <optional>
#include <string>
#include <string_view>

#include "base_pack.hpp"
#include "disc_description.hpp"
#include "schema_check.hpp"
#include "validate.hpp"

using namespace dwe::dwx;

namespace {

// The message of a failed result. doctest builds a message even when the check passes, so it cannot
// call error().
template <typename T>
std::string errorOf(const dwe::core::Result<T>& result) {
  return result ? std::string{} : result.error().message;
}

bool hasOutput(const ExtractionRun& run, std::string_view prefix) {
  return std::ranges::any_of(run.outputs, [prefix](const OutputFile& output) {
    return output.id.str().starts_with(prefix);
  });
}

std::ptrdiff_t extractorCount(const ExtractionRun& run, std::string_view extractor) {
  return std::ranges::count(run.files, extractor, &FileReport::extractor);
}

const FileReport& fileReport(const ExtractionRun& run, std::string_view path) {
  const auto found =
      std::ranges::find(run.files, path, [](const FileReport& report) { return report.file.path; });
  REQUIRE(found != run.files.end());
  return *found;
}

const OutputFile& findOutput(const ExtractionRun& run, std::string_view id) {
  const auto found =
      std::ranges::find(run.outputs, id, [](const OutputFile& output) { return output.id.str(); });
  REQUIRE(found != run.outputs.end());
  return *found;
}

std::string_view textOf(const OutputFile& output) {
  return {reinterpret_cast<const char*>(output.bytes.data()), output.bytes.size()};
}

void checkCoverage(const CoverageSummary& summary) {
  CHECK(summary.files > 500);
  CHECK(summary.extracted + summary.partial >= 50);
  // Every file of the disc has an extractor.
  CHECK(summary.pending == 0);
}

void checkImagesAndMaps(const ExtractionRun& run) {
  CHECK(extractorCount(run, "tim_pack") == 2);
  CHECK(extractorCount(run, "stacked_tim") == 2);
  CHECK(extractorCount(run, "tim_file") > 10);
  CHECK(extractorCount(run, "executable") == 1);
  CHECK(extractorCount(run, "boot_config") == 1);
  // Every map file but one has a MAP_ENTRIES record; the one without gives its options itself.
  // Background palettes past the third are never shown, so every map and background is extracted.
  CHECK(extractorCount(run, "map") > 200);
  CHECK(extractorCount(run, "map_background") == extractorCount(run, "map"));
  CHECK(std::ranges::none_of(run.files, [](const FileReport& report) {
    return report.extractor.starts_with("map") && report.status != FileStatus::Extracted;
  }));
  CHECK(hasOutput(run, "map/mgen17/data"));
  // The new-game script sets the partner's starting stats (formats::script::findNewGameStats).
  CHECK(hasOutput(run, "data/new_game_stats"));
  CHECK(extractorCount(run, "arena_collision") == 2);
}

void checkSoundBanks(const ExtractionRun& run) {
  // The seven sound files, every bank and sequence understood.
  CHECK(extractorCount(run, "sound_bank") == 7);
  for (const auto& report : run.files) {
    if (report.extractor == "sound_bank") {
      CHECK_MESSAGE(report.status == FileStatus::Extracted, report.file.path);
    }
  }
}

void checkScriptsAndMovies(const ExtractionRun& run) {
  // DG.SCN's script 0 is a copy of MAPHEAD.SCN, so the map header alone is story/000.
  const FileReport& pack = fileReport(run, "SCN/DG.SCN");
  CHECK(std::ranges::any_of(pack.notes, [](const std::string& note) {
    return note.contains("script 0 is a copy of SCN/MAPHEAD.SCN");
  }));
  CHECK(std::ranges::none_of(
      pack.unknowns, [](const std::string& unknown) { return unknown.contains("is not a copy"); }));
  CHECK(hasOutput(run, "story/000"));
  CHECK(hasOutput(run, "story/001"));
  CHECK(extractorCount(run, "padding") == 1);
  CHECK(fileReport(run, "MMM.DAT").status == FileStatus::Extracted);
  CHECK(extractorCount(run, "movie") == 4);
  CHECK(fileReport(run, "MOVIE/OP1.STR").status == FileStatus::Extracted);
}

void checkOverlays(const ExtractionRun& run) {
  // Every overlay is understood, SHOP_REL.BIN through its data map: its tables match the
  // executable's copies but for one row of characters.
  CHECK(extractorCount(run, "overlay") == 16);
  CHECK(std::ranges::all_of(run.files, [](const FileReport& report) {
    return report.extractor != "overlay" || report.status == FileStatus::Extracted;
  }));
  const FileReport& shop = fileReport(run, "SHOP_REL.BIN");
  CHECK(std::ranges::count_if(shop.notes, [](const std::string& note) {
          return note.contains("same bytes as the executable's copy");
        }) == 8);
  CHECK(std::ranges::count_if(shop.notes, [](const std::string& note) {
          return note.contains("1 of its bytes differ");
        }) == 1);
}

void checkGameTables(const ExtractionRun& run) {
  for (const std::string_view document :
       {"data/fishing", "data/stadium", "data/versus", "data/training"}) {
    CHECK(hasOutput(run, document));
  }
  // A new game spawns on a step cell of its first map that runs the opening at once (map.c:
  // initializeMap, tamer.c: checkMapInteraction): data/new_game_story keeps where it goes and what
  // it sets.
  const std::string_view storyYaml = textOf(findOutput(run, "data/new_game_story"));
  CHECK_MESSAGE(
      storyYaml.contains("opening:\n  exit: 9\n  section: 54\n  to:\n    map: topn01\n    exit: 9\n"
                         "  sets:\n  - 54\n  - 55\n  - 75\n"),
      storyYaml);
  // Every table document matches its schema.
  for (const OutputFile& output : run.outputs) {
    const std::string id = output.id.str();
    if (!id.starts_with("data/")) {
      continue;
    }
    const auto parsed = dwe::core::parseYaml(textOf(output));
    REQUIRE_MESSAGE(parsed.has_value(), id);
    CHECK_MESSAGE(dwe::formats::test::checkAgainstSchema(*parsed, id.substr(5)).empty(), id);
  }
}

void checkMainText(const ExtractionRun& run) {
  // The original's text is a flat table of "<block>.<slot>" keys (apps/docs/formats/texts.md).
  const std::string_view mainYaml = textOf(findOutput(run, "text/en/main"));
  const auto parsedText = dwe::core::parseYaml(mainYaml);
  REQUIRE(parsedText.has_value());
  CHECK(parsedText->find("strings") == nullptr);
  const auto mainTable = dwe::assets::parseTextTable(
      {.kind = dwe::assets::TextTableKind::Game, .language = "en", .name = "main"}, mainYaml);
  REQUIRE_MESSAGE(mainTable.has_value(), errorOf(mainTable));
  CHECK(mainTable->contains("main.map_names.0001"));
  CHECK(mainTable->contains("main.move_names.0000"));
}

void checkAssetNames(const ExtractionRun& run, const CoverageSummary& summary) {
  CHECK(hasOutput(run, "digimon/agum/species"));
  CHECK_FALSE(hasOutput(run, "data/digimon"));
  CHECK_FALSE(hasOutput(run, "data/skeletons"));
  CHECK(hasOutput(run, "data/maps"));
  CHECK(hasOutput(run, "map/"));
  CHECK(hasOutput(run, "music/033/font"));
  CHECK(hasOutput(run, "sound/vball/070/bank"));
  // With the tables, Digimon textures are named, never numbered.
  CHECK(hasOutput(run, "digimon/"));
  CHECK_FALSE(hasOutput(run, "digimon/0"));
  CHECK_FALSE(hasOutput(run, "digimon/1"));
  // ALLTIM's 180 Digimon textures and CARD.ALL's 66 cards, with their metadata.
  CHECK(summary.outputs > (180 + 66) * 2);
}

// The base pack written to a folder: it mounts, and dwx validate finds every document following its
// schema, every reference and contract holding and every asset opening with the engine's readers.
void checkWrittenPackValidates(const ExtractionRun& run, const DiscInfo& info,
                               const CoverageSummary& summary) {
  const dwe::test_support::TempFolder temp;
  REQUIRE(prepareOutputFolder(temp.path() / "base", false).has_value());
  const auto written = writeBasePack(temp.path() / "base", run, info);
  REQUIRE_MESSAGE(written.has_value(), errorOf(written));
  const auto assets = checkBasePack(temp.path() / "base", run);
  REQUIRE_MESSAGE(assets.has_value(), errorOf(assets));
  CHECK(*assets == summary.outputs + 1);

  const dwe::assets::DiskFileSystem disk;
  const auto report = validatePacks(disk, temp.path() / "base", DWE_SCHEMA_DIR, {},
                                    dwe::assets::PackOrigin::Engine);
  REQUIRE_MESSAGE(report.has_value(), errorOf(report));
  for (const ValidationProblem& problem : report->problems) {
    MESSAGE(
        std::format("{}:{}:{}: {}", problem.file, problem.line, problem.column, problem.message));
  }
  CHECK(report->problems.empty());
  CHECK(report->assets == *assets);
  CHECK(report->contracts > 170);
}

} // namespace

TEST_CASE("the user's disc: the base pack the extractor writes mounts, validates and opens") {
  const std::optional<std::filesystem::path> mountedPath = dwe::test_support::userDisc();
  if (!mountedPath) {
    MESSAGE("DWE_DISC is not set: skipping the test on the user's disc");
    return;
  }
  auto image = dwe::formats::disc::DiscImage::open(*mountedPath);
  REQUIRE_MESSAGE(image.has_value(), errorOf(image));
  const auto volume = dwe::formats::disc::readIsoVolume(*image);
  REQUIRE_MESSAGE(volume.has_value(), errorOf(volume));
  const DiscDescription description = describeDisc(*image, *volume);
  REQUIRE(description.warnings.empty());
  REQUIRE(description.tables.has_value());
  const DiscInfo& info = description.info;
  const Disc disc{*image, *volume, info, description.tables ? &*description.tables : nullptr};

  const auto run = runExtractors(disc, extractors());
  REQUIRE_MESSAGE(run.has_value(), errorOf(run));
  const CoverageSummary summary = summarize(*run);
  checkCoverage(summary);
  checkImagesAndMaps(*run);
  checkSoundBanks(*run);
  checkScriptsAndMovies(*run);
  checkOverlays(*run);
  checkGameTables(*run);
  checkMainText(*run);
  checkAssetNames(*run, summary);
  checkWrittenPackValidates(*run, info, summary);
}
