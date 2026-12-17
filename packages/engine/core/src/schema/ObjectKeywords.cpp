#include <CoreMessages.hpp>

#include <array>
#include <format>

#include "schema/SchemaCompiler.hpp"
#include "schema/SchemaKeyword.hpp"
#include "schema/SchemaScalars.hpp"

namespace dwe::core {

namespace {

Result<void> readProperties(const KeywordInput& input) {
  if (!input.value.isMapping()) {
    return fail(std::format("{}: must be a mapping", input.path));
  }
  for (const YamlEntry& property : input.value.entries()) {
    const auto child =
        input.compiler.compileNew(property.value, std::format("{}/{}", input.path, property.key));
    if (!child) {
      return std::unexpected{child.error()};
    }
    input.node.object.properties.emplace_back(property.key, *child);
  }
  return {};
}

// Each key of patternProperties is a pattern, compiled like the pattern keyword's, and its value
// the schema of the properties whose names it matches.
Result<void> readPatternProperties(const KeywordInput& input) {
  if (!input.value.isMapping()) {
    return fail(formatMessage(messages::SchemaNotMapping, input.path));
  }
  for (const YamlEntry& property : input.value.entries()) {
    const std::string propertyPath = std::format("{}/{}", input.path, property.key);
    auto pattern = SchemaPattern::compile(property.key);
    if (!pattern) {
      return fail(
          formatMessage(messages::SchemaPatternInvalid, propertyPath, pattern.error().message));
    }
    const auto child = input.compiler.compileNew(property.value, propertyPath);
    if (!child) {
      return std::unexpected{child.error()};
    }
    input.node.object.patternProperties.emplace_back(input.compiler.addPattern(std::move(*pattern)),
                                                     *child);
  }
  return {};
}

Result<void> readRequired(const KeywordInput& input) {
  if (!input.value.isSequence()) {
    return fail(std::format("{}: must be a list of keys", input.path));
  }
  for (const YamlNode& name : input.value.items()) {
    if (!name.isScalar()) {
      return fail(std::format("{}: must be a list of keys", input.path));
    }
    input.node.object.required.push_back(name.text());
  }
  return {};
}

Result<void> readAdditionalProperties(const KeywordInput& input) {
  ObjectRules& rules = input.node.object;
  if (input.value.isMapping()) {
    return readSchemaInto(input, rules.additional);
  }
  if (!input.value.isScalar() || scalarType(input.value) != ScalarType::Boolean) {
    return fail(std::format("{}: must be true, false or a schema", input.path));
  }
  rules.additionalAllowed = isTrueText(input.value.text());
  return {};
}

const std::array<Keyword, 7> ObjectKeywordList = {{
    {"properties", readProperties},
    {"patternProperties", readPatternProperties},
    {"required", readRequired},
    {"additionalProperties", readAdditionalProperties},
    {"minProperties",
     [](const KeywordInput& input) {
       return readCountInto(input, input.node.object.minProperties);
     }},
    {"maxProperties",
     [](const KeywordInput& input) {
       return readCountInto(input, input.node.object.maxProperties);
     }},
    {"propertyNames",
     [](const KeywordInput& input) {
       return readSchemaInto(input, input.node.object.propertyNames);
     }},
}};

} // namespace

std::span<const Keyword> objectKeywords() {
  return ObjectKeywordList;
}

} // namespace dwe::core
