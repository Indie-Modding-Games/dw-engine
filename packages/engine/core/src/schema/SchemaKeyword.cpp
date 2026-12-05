#include "schema/SchemaKeyword.hpp"

#include <charconv>
#include <format>
#include <system_error>

#include "schema/SchemaCompiler.hpp"
#include "schema/SchemaScalars.hpp"

namespace dwe::core {

namespace {

const Keyword* findIn(std::span<const Keyword> keywords, std::string_view name) {
  for (const Keyword& keyword : keywords) {
    if (keyword.name == name) {
      return &keyword;
    }
  }
  return nullptr;
}

} // namespace

const Keyword* findKeyword(std::string_view name) {
  for (const auto group :
       {objectKeywords(), arrayKeywords(), numberKeywords(), stringKeywords(), valueKeywords()}) {
    if (const Keyword* keyword = findIn(group, name)) {
      return keyword;
    }
  }
  return nullptr;
}

Result<std::size_t> readCount(const YamlNode& value, const std::string& path) {
  if (!value.isScalar() || scalarType(value) != ScalarType::Integer) {
    return fail(std::format("{}: must be a whole number of 0 or more", path));
  }
  std::size_t count = 0;
  const std::string& text = value.text();
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), count);
  if (error != std::errc{} || end != text.data() + text.size()) {
    return fail(std::format("{}: must be a whole number of 0 or more", path));
  }
  return count;
}

Result<void> readCountInto(const KeywordInput& input, std::optional<std::size_t>& slot) {
  const auto count = readCount(input.value, input.path);
  if (!count) {
    return std::unexpected{count.error()};
  }
  slot = *count;
  return {};
}

Result<void> readSchemaInto(const KeywordInput& input, std::optional<std::size_t>& slot) {
  const auto child = input.compiler.compileNew(input.value, input.path);
  if (!child) {
    return std::unexpected{child.error()};
  }
  slot = *child;
  return {};
}

} // namespace dwe::core
