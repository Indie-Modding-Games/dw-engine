#include "text/TextTagSyntax.hpp"

#include "text/TextCharset.hpp"

namespace dwe::formats::text {

void appendCharacter(std::string& text, char32_t character) {
  if (character == '{') {
    text += "{{";
  } else if (character == '}') {
    text += "}}";
  } else {
    appendUtf8(text, character);
  }
}

core::Result<std::vector<Token>> tokenize(std::string_view text) {
  std::vector<Token> tokens;
  while (!text.empty()) {
    if (text.starts_with("{{") || text.starts_with("}}")) {
      tokens.push_back(
          Token{.character = static_cast<char32_t>(text[0]), .name = {}, .argument = {}});
      text.remove_prefix(2);
      continue;
    }
    if (text[0] == '}') {
      return core::fail("a '}' that closes no tag; write a literal one as \"}}\"");
    }
    if (text[0] == '{') {
      const std::size_t close = text.find('}');
      if (close == std::string_view::npos) {
        return core::fail("a tag without its '}'");
      }
      const std::string_view tag = text.substr(1, close - 1);
      const std::size_t colon = tag.find(':');
      tokens.push_back(
          Token{.character = std::nullopt,
                .name = tag.substr(0, colon),
                .argument = colon == std::string_view::npos ? "" : tag.substr(colon + 1)});
      text.remove_prefix(close + 1);
      continue;
    }
    const auto character = takeUtf8(text);
    if (!character) {
      return core::fail("the text is not valid UTF-8");
    }
    tokens.push_back(Token{.character = character, .name = {}, .argument = {}});
  }
  return tokens;
}

} // namespace dwe::formats::text
