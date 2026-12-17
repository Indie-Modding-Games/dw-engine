#include <array>
#include <format>
#include <vector>

#include "schema/SchemaCompiler.hpp"
#include "schema/SchemaKeyword.hpp"
#include "schema/SchemaTypes.hpp"

namespace dwe::core {

namespace {

Result<TypeMask> readTypeName(const YamlNode& name, const std::string& path) {
  for (const auto& [text, bit] : TypeNames) {
    if (name.isScalar() && name.text() == text) {
      return bit;
    }
  }
  return fail(std::format("{}: unknown type '{}'", path, name.isScalar() ? name.text() : "?"));
}

Result<void> readType(const KeywordInput& input) {
  if (input.value.isScalar()) {
    const auto bit = readTypeName(input.value, input.path);
    if (!bit) {
      return std::unexpected{bit.error()};
    }
    input.node.types = *bit;
    return {};
  }
  if (!input.value.isSequence() || input.value.items().empty()) {
    return fail(std::format("{}: must be a type name or a list of them", input.path));
  }
  TypeMask mask = 0;
  for (const YamlNode& name : input.value.items()) {
    const auto bit = readTypeName(name, input.path);
    if (!bit) {
      return std::unexpected{bit.error()};
    }
    mask |= *bit;
  }
  input.node.types = mask;
  return {};
}

Result<void> readReference(const KeywordInput& input) {
  const auto target = input.compiler.readReference(input.value, input.path);
  if (!target) {
    return std::unexpected{target.error()};
  }
  input.node.applied.ref = *target;
  return {};
}

Result<void> readSchemaList(const KeywordInput& input, std::vector<std::size_t>& schemas) {
  if (!input.value.isSequence() || input.value.items().empty()) {
    return fail(std::format("{}: must be a list of schemas", input.path));
  }
  for (std::size_t i = 0; i < input.value.items().size(); ++i) {
    const auto child =
        input.compiler.compileNew(input.value.items()[i], std::format("{}/{}", input.path, i));
    if (!child) {
      return std::unexpected{child.error()};
    }
    schemas.push_back(*child);
  }
  return {};
}

Result<void> readEnum(const KeywordInput& input) {
  if (!input.value.isSequence() || input.value.items().empty()) {
    return fail(std::format("{}: must be a list of values", input.path));
  }
  input.node.value.allowed.emplace(input.value.items().begin(), input.value.items().end());
  return {};
}

Result<void> readConst(const KeywordInput& input) {
  input.node.value.constant = input.value;
  return {};
}

const std::array<Keyword, 7> ValueKeywordList = {{
    {"type", readType},
    {"$ref", readReference},
    {"enum", readEnum},
    {"const", readConst},
    {"anyOf",
     [](const KeywordInput& input) { return readSchemaList(input, input.node.applied.anyOf); }},
    {"oneOf",
     [](const KeywordInput& input) { return readSchemaList(input, input.node.applied.oneOf); }},
    {"not",
     [](const KeywordInput& input) { return readSchemaInto(input, input.node.applied.negated); }},
}};

} // namespace

std::span<const Keyword> valueKeywords() {
  return ValueKeywordList;
}

} // namespace dwe::core
