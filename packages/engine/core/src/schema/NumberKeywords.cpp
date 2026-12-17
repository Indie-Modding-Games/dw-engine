#include <array>
#include <format>

#include "schema/SchemaKeyword.hpp"
#include "schema/SchemaScalars.hpp"

namespace dwe::core {

namespace {

Result<void> readLimitInto(const KeywordInput& input, std::optional<double>& slot) {
  if (!input.value.isScalar() || !isNumeric(scalarType(input.value))) {
    return fail(std::format("{}: must be a number", input.path));
  }
  slot = numberValue(input.value, scalarType(input.value));
  return {};
}

const std::array<Keyword, 4> NumberKeywordList = {{
    {"minimum",
     [](const KeywordInput& input) { return readLimitInto(input, input.node.number.minimum); }},
    {"maximum",
     [](const KeywordInput& input) { return readLimitInto(input, input.node.number.maximum); }},
    {"exclusiveMinimum",
     [](const KeywordInput& input) {
       return readLimitInto(input, input.node.number.exclusiveMinimum);
     }},
    {"exclusiveMaximum",
     [](const KeywordInput& input) {
       return readLimitInto(input, input.node.number.exclusiveMaximum);
     }},
}};

} // namespace

std::span<const Keyword> numberKeywords() {
  return NumberKeywordList;
}

} // namespace dwe::core
