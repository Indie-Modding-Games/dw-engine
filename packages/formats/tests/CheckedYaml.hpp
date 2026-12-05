#pragma once

// A document checked against its schema in packages/content/schemas and written as YAML.

#include <CoreYaml.hpp>

#include <doctest/doctest.h>

#include <string>
#include <string_view>

#include "schema_check.hpp"

namespace yaml_check {

// The text of a document that matches the schema `schema`, which the test requires to write.
inline std::string checkedYaml(const dwe::core::YamlNode& document, std::string_view schema) {
  const auto problems = dwe::formats::test::checkAgainstSchema(document, schema);
  CHECK_MESSAGE(problems.empty(), (problems.empty() ? std::string{} : problems.front()));
  auto text = dwe::core::emitYaml(document);
  REQUIRE_MESSAGE(text.has_value(), (text ? std::string{} : text.error().message));
  return std::move(*text);
}

} // namespace yaml_check
