#include <array>
#include <format>

#include "schema/SchemaCompiler.hpp"
#include "schema/SchemaKeyword.hpp"
#include "schema/SchemaScalars.hpp"

namespace dwe::core {

namespace {

Result<void> readPattern(const KeywordInput& input) {
  if (!input.value.isScalar() || scalarType(input.value) != ScalarType::String) {
    return fail(std::format("{}: must be a string", input.path));
  }
  auto pattern = SchemaPattern::compile(input.value.text());
  if (!pattern) {
    return fail(std::format("{}: {}", input.path, pattern.error().message));
  }
  input.node.string.pattern = input.compiler.addPattern(std::move(*pattern));
  return {};
}

const std::array<Keyword, 3> StringKeywordList = {{
    {"minLength",
     [](const KeywordInput& input) { return readCountInto(input, input.node.string.minLength); }},
    {"maxLength",
     [](const KeywordInput& input) { return readCountInto(input, input.node.string.maxLength); }},
    {"pattern", readPattern},
}};

} // namespace

std::span<const Keyword> stringKeywords() {
  return StringKeywordList;
}

} // namespace dwe::core
