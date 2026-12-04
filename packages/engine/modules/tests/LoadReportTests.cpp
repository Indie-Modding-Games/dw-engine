#include <LoadReport.hpp>
#include <ReferenceFallback.hpp>
#include <dwe/core/yaml.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace dwe::modules {
namespace {

std::string readText(const std::filesystem::path& file) {
  std::ifstream stream{file, std::ios::binary};
  return {std::istreambuf_iterator<char>{stream}, {}};
}

TEST_CASE("the load report notes each thing once, with its reference's plan B") {
  LoadReport report;
  report.add(Reference::OptionalFeature, "netplay", "no network: the co-op menu is hidden");
  report.add(Reference::OptionalFeature, "netplay", "no network: the co-op menu is hidden");
  report.add(Reference::EvolutionEdge, "edge agumon to greymon", "greymon is not installed");
  REQUIRE(report.notes().size() == 2);
  CHECK(report.notes()[1].outcome == LoadOutcome::Pruned);
  CHECK(report.disabled("netplay"));
  CHECK_FALSE(report.disabled("edge agumon to greymon"));
  CHECK(report.noted(Reference::EvolutionEdge, "edge agumon to greymon"));
}

TEST_CASE("every kind of reference has a written plan B, in the order of the enum") {
  const auto fallbacks = referenceFallbacks();
  for (std::size_t index = 0; index < fallbacks.size(); ++index) {
    CAPTURE(fallbacks[index].name);
    CHECK(static_cast<std::size_t>(fallbacks[index].reference) == index);
    CHECK_FALSE(fallbacks[index].name.empty());
    CHECK_FALSE(fallbacks[index].fallback.empty());
  }
  CHECK(fallbacks.back().reference == Reference::SaveData);
}

TEST_CASE("a kept report rewrites its file after each note, naming the plan B") {
  const auto file = std::filesystem::temp_directory_path() / "dwe-load-report-test.yaml";
  LoadReport report;
  REQUIRE(report.keepWritten(file).has_value());
  report.add(Reference::Mod, "broken_mod", "data/items.yaml: line 3: bad indent");
  report.essential("agum", "rules original: the new game's partner");
  auto root = core::parseYaml(readText(file));
  REQUIRE(root.has_value());
  const core::YamlNode* notes = root->find("notes");
  REQUIRE(notes != nullptr);
  REQUIRE(notes->items().size() == 1);
  const core::YamlNode& note = notes->items().front();
  CHECK(note.find("reference")->text() == "mod");
  CHECK(note.find("kind")->text() == "disabled");
  CHECK(note.find("fallback")->text() == fallbackOf(Reference::Mod).fallback);
  CHECK(root->find("essentials")->items().front().find("what")->text() == "agum");
  std::filesystem::remove(file);
}

} // namespace
} // namespace dwe::modules
