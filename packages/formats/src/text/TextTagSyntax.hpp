#pragma once

#include <CoreError.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The tag syntax of encoded text: literal braces are doubled, tags are {name} or {name:argument}.
namespace dwe::formats::text {

void appendCharacter(std::string& text, char32_t character);

// A piece of encoded text: a character, or the name and argument of a tag.
struct Token {
  std::optional<char32_t> character;
  std::string_view name;
  std::string_view argument;
};

// Splits text into characters and tags.
core::Result<std::vector<Token>> tokenize(std::string_view text);

} // namespace dwe::formats::text
