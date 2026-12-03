#pragma once

#include <dwe/core/error.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// The tokens of the Lua the story reader takes: names, whole numbers, strings and the few symbols
// its statements use.
namespace dwe::formats::script::lua {

inline constexpr int HexBase = 16;
inline constexpr int DecimalBase = 10;

enum class TokenKind : std::uint8_t { Name, Number, String, Symbol, End };

struct Token {
  TokenKind kind = TokenKind::End;
  std::string text; // a name, a string's value or a symbol
  std::int64_t number = 0;
  std::size_t line = 0;
  // Where it is in the code: its first character and the one after its last.
  std::size_t begin = 0;
  std::size_t end = 0;
};

// The tokens of the code, ending with one of kind End; fails with "line N: ..." on what the reader
// does not take.
core::Result<std::vector<Token>> tokenize(std::string_view code);

} // namespace dwe::formats::script::lua
