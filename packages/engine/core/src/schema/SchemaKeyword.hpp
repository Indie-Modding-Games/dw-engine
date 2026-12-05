#pragma once

#include <CoreError.hpp>
#include <CoreYaml.hpp>

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "schema/SchemaNode.hpp"

namespace dwe::core {

class SchemaCompiler;

// What a keyword reader gets: the keyword and its value, and the node it fills in.
struct KeywordInput {
  SchemaCompiler& compiler;
  SchemaNode& node;
  std::string_view key;
  const YamlNode& value;
  const std::string& path; // of the keyword
};

using KeywordReader = Result<void> (*)(const KeywordInput& input);

struct Keyword {
  std::string_view name;
  KeywordReader read;
};

// The keywords by what they apply to; each is in its own file.
std::span<const Keyword> objectKeywords();
std::span<const Keyword> arrayKeywords();
std::span<const Keyword> numberKeywords();
std::span<const Keyword> stringKeywords();
std::span<const Keyword> valueKeywords();

// The reader of a keyword the schema supports.
const Keyword* findKeyword(std::string_view name);

// A whole number of 0 or more.
Result<std::size_t> readCount(const YamlNode& value, const std::string& path);
Result<void> readCountInto(const KeywordInput& input, std::optional<std::size_t>& slot);

// The value is a schema, compiled as a node of its own.
Result<void> readSchemaInto(const KeywordInput& input, std::optional<std::size_t>& slot);

} // namespace dwe::core
