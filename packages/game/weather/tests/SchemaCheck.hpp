#pragma once

#include <CoreYaml.hpp>
#include <JsonSchema.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <format>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>

namespace weather_test {

inline std::string readText(const std::filesystem::path& path) {
  std::ifstream file{path};
  std::stringstream text;
  text << file.rdbuf();
  return text.str();
}

// A schema of the source tree's schema folder (DWE_SCHEMA_DIR), by file name.
inline dwe::core::JsonSchema schemaNamed(std::string_view file) {
  auto tree = dwe::core::parseYaml(readText(std::filesystem::path{DWE_SCHEMA_DIR} / file));
  REQUIRE(tree.has_value());
  auto schema = dwe::core::JsonSchema::compile(*tree);
  REQUIRE(schema.has_value());
  return std::move(*schema);
}

// The schema's problems with a document, one per line.
inline std::string problemsOf(const dwe::core::JsonSchema& schema, const std::string& yaml) {
  auto document = dwe::core::parseYaml(yaml);
  REQUIRE(document.has_value());
  std::string problems;
  for (const dwe::core::SchemaProblem& problem : schema.check(*document).problems) {
    problems +=
        std::format("{}:{}: {}: {}\n", problem.line, problem.column, problem.path, problem.message);
  }
  return problems;
}

} // namespace weather_test
