#include <FileSystem.hpp>
#include <TempFolder.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "validate.hpp"

using dwe::dwx::ValidationProblem;
using dwe::test_support::TempFolder;

namespace {

bool leftOut(const dwe::dwx::ValidationReport& report, std::string_view folder) {
  return std::ranges::any_of(report.problems, [folder](const ValidationProblem& problem) {
    return problem.file.contains(folder) && problem.message.contains("leaves this species out");
  });
}

} // namespace

TEST_CASE("dwx validate reads a pack's species folders as the game reads the launcher's") {
  const TempFolder folder;
  folder.write("my_mod/pack.yaml", "id: my_mod\nversion: 1.0.0\nlayer: mods\n");
  const std::filesystem::path sample =
      std::filesystem::path{DWE_SCHEMA_DIR}.parent_path() / "examples/species/sample.pebblemon";
  std::filesystem::create_directories(folder.path() / "my_mod/species");
  std::filesystem::copy(sample, folder.path() / "my_mod/species/sample.pebblemon",
                        std::filesystem::copy_options::recursive);
  folder.write("my_mod/species/me.broken/species.yaml", "nonsense: 1\n");

  const dwe::assets::DiskFileSystem disk;
  const auto report = dwe::dwx::validatePacks(disk, folder.path() / "my_mod", DWE_SCHEMA_DIR, {},
                                              dwe::assets::PackOrigin::Mod);
  REQUIRE_MESSAGE(report.has_value(), (report ? std::string{} : report.error().message));
  CHECK(report->species == 2);
  CHECK(leftOut(*report, "me.broken"));
  CHECK_FALSE(leftOut(*report, "sample.pebblemon"));
}

TEST_CASE("dwx validate finds a species of a pack's species folders where the pack names it") {
  const TempFolder folder;
  folder.write("engine/base/pack.yaml", "id: base\nversion: 1.0.0\nlayer: base\n");
  folder.write("engine/game/pack.yaml",
               "id: game\nversion: 1.0.0\nlayer: base\nschemas:\n  map_patch: [\"map/*/patch\"]\n");
  folder.write("my_mod/pack.yaml", "id: my_mod\nversion: 1.0.0\nlayer: mods\n");
  folder.write("my_mod/map/mayo01/patch.yaml",
               "npcs:\n- { index: 0, digimon: \"sample:pebblemon\" }\n");
  const dwe::assets::DiskFileSystem disk;
  const auto unknown = [&] {
    const std::vector<std::filesystem::path> with{folder.path() / "engine"};
    const auto report = dwe::dwx::validatePacks(disk, folder.path() / "my_mod", DWE_SCHEMA_DIR,
                                                with, dwe::assets::PackOrigin::Mod);
    REQUIRE_MESSAGE(report.has_value(), (report ? std::string{} : report.error().message));
    // The species folders are checked as species folders, not as the pack's documents.
    CHECK(std::ranges::none_of(report->problems, [](const ValidationProblem& problem) {
      return problem.message.contains("no schema rule") || problem.message.contains("/bank,");
    }));
    return std::ranges::any_of(report->problems, [](const ValidationProblem& problem) {
      return problem.message.contains("digimon/sample/pebblemon/model, which no pack has");
    });
  };
  CHECK(unknown());
  std::filesystem::create_directories(folder.path() / "my_mod/species");
  std::filesystem::copy(
      std::filesystem::path{DWE_SCHEMA_DIR}.parent_path() / "examples/species/sample.pebblemon",
      folder.path() / "my_mod/species/sample.pebblemon", std::filesystem::copy_options::recursive);
  CHECK_FALSE(unknown());
}
