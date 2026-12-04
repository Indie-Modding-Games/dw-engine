#include <SpeciesFolder.hpp>
#include <dwe/assets/file_system.hpp>
#include <dwe/core/json_schema.hpp>
#include <dwe/core/yaml.hpp>

#include <doctest/doctest.h>

#include <array>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>

namespace dwe::species {

namespace {

const std::filesystem::path Sample =
    std::filesystem::path{DWE_SPECIES_EXAMPLES} / "sample.pebblemon";

std::string readText(const std::filesystem::path& path) {
  std::ifstream file{path, std::ios::binary};
  return {std::istreambuf_iterator<char>{file}, {}};
}

// The schema's problems with a file of the sample, one per line.
std::string problemsOf(std::string_view schemaFile, const std::filesystem::path& file) {
  auto tree = core::parseYaml(readText(std::filesystem::path{DWE_SCHEMA_DIR} / schemaFile));
  REQUIRE(tree.has_value());
  constexpr std::array<std::string_view, 1> Annotations{"assetReference"};
  auto schema = core::JsonSchema::compile(*tree, Annotations);
  REQUIRE_MESSAGE(schema.has_value(), schema.error().message);
  auto document = core::parseYaml(readText(file));
  REQUIRE_MESSAGE(document.has_value(), file.string());
  std::string problems;
  for (const core::SchemaProblem& problem : schema->check(*document).problems) {
    problems += std::format("{}:{}: {}\n", file.filename().string(), problem.path, problem.message);
  }
  return problems;
}

} // namespace

TEST_CASE("the sample species follows the schemas and reads, with its name in nine languages") {
  CHECK(problemsOf("species.schema.json", Sample / "species.yaml") == std::string{});
  CHECK(problemsOf("species_edges.schema.json", Sample / "evolution.yaml") == std::string{});
  CHECK(problemsOf("species_chart.schema.json", Sample / "chart.yaml") == std::string{});
  CHECK(problemsOf("model_contract.schema.json", Sample / "contract.yaml") == std::string{});
  const assets::DiskFileSystem disk;
  const auto folder = SpeciesFolder::read(disk, Sample);
  REQUIRE_MESSAGE(folder.has_value(), folder.error().message);
  constexpr std::array Languages{"en", "de", "es", "fr", "ja", "ko", "pt", "ru", "zh"};
  for (const std::string_view language : Languages) {
    CHECK(problemsOf("species_text.schema.json",
                     Sample / "text" / std::format("{}.yaml", language)) == std::string{});
    CHECK(folder->texts().contains(std::string{language}));
  }
}

} // namespace dwe::species
