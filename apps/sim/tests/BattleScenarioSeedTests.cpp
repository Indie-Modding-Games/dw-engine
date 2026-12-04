#include <dwe/content/game_content.hpp>
#include <dwe/sim/scenario.hpp>
#include <dwe/sim/sim_options.hpp>
#include <dwe/sim/simulation.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>

namespace dwe::sim {

namespace {

std::filesystem::path duelGolden() {
  return std::filesystem::path{DWE_SIM_GOLDEN} / "battle-duel-runs.csv";
}

template <typename T>
std::string errorOf(const core::Result<T>& result) {
  return result ? std::string{} : result.error().message;
}

const assets::VirtualFileSystem& standInContent() {
  static const auto mounted = content::GameContent::mount(DWE_STAND_IN_CONTENT, {});
  REQUIRE_MESSAGE(mounted.has_value(), errorOf(mounted));
  return (*mounted)->files();
}

SimOptions duelOptions(std::size_t threads, std::uint64_t seed) {
  SimOptions options;
  options.scenario = "battle";
  options.runs = 16;
  options.seed = seed;
  options.threads = threads;
  options.parameters = {{"partner", "tsfa"}, {"enemies", "tsfb"}};
  return options;
}

SimulationReport duel(std::size_t threads, std::uint64_t seed) {
  auto report = simulate(standInContent(), builtInScenarios(), duelOptions(threads, seed));
  REQUIRE_MESSAGE(report.has_value(), errorOf(report));
  return std::move(*report);
}

std::string fileText(const std::filesystem::path& path) {
  std::ifstream file{path, std::ios::binary};
  return {std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
}

// DWE_UPDATE_GOLDEN=1 writes the runs as the new golden file, to look at in the diff.
void updateGoldenWhenAsked(const std::string& runs) {
  if (std::getenv("DWE_UPDATE_GOLDEN") == nullptr) {
    return;
  }
  std::ofstream{duelGolden(), std::ios::binary} << runs;
}

} // namespace

TEST_CASE("the battle scenario's duel on stand-in fighters plays the runs of its golden file") {
  constexpr std::uint64_t Seed = 42;
  const SimulationReport report = duel(1, Seed);
  updateGoldenWhenAsked(report.runsCsv);
  const std::string golden = fileText(duelGolden());
  REQUIRE_FALSE(golden.empty());
  CHECK(report.runsCsv == golden);
  CHECK(report.markdown.contains("| unfinished | 16 | 0 | 0 | 0 |"));
}

TEST_CASE("the battle scenario's duel gives the same report on one thread and on four") {
  constexpr std::uint64_t Seed = 42;
  const SimulationReport alone = duel(1, Seed);
  const SimulationReport shared = duel(4, Seed);
  CHECK(alone.markdown == shared.markdown);
  CHECK(alone.runsCsv == shared.runsCsv);
  CHECK(duel(1, Seed + 1).runsCsv != alone.runsCsv);
}

} // namespace dwe::sim
