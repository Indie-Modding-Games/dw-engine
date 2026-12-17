#include <array>
#include <format>

#include "schema/SchemaKeyword.hpp"
#include "schema/SchemaScalars.hpp"

namespace dwe::core {

namespace {

Result<void> readUniqueItems(const KeywordInput& input) {
  if (!input.value.isScalar() || scalarType(input.value) != ScalarType::Boolean) {
    return fail(std::format("{}: must be true or false", input.path));
  }
  input.node.array.uniqueItems = isTrueText(input.value.text());
  return {};
}

const std::array<Keyword, 4> ArrayKeywordList = {{
    {"items",
     [](const KeywordInput& input) { return readSchemaInto(input, input.node.array.items); }},
    {"uniqueItems", readUniqueItems},
    {"minItems",
     [](const KeywordInput& input) { return readCountInto(input, input.node.array.minItems); }},
    {"maxItems",
     [](const KeywordInput& input) { return readCountInto(input, input.node.array.maxItems); }},
}};

} // namespace

std::span<const Keyword> arrayKeywords() {
  return ArrayKeywordList;
}

} // namespace dwe::core
