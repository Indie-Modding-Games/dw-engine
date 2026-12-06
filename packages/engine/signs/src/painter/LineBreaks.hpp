#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

// Where a sign's text may break into lines when it is fitted to its box.
namespace dwe::signs::painter {

bool isCjk(char32_t codePoint);

// The text cut at the places it may break: words[i] and words[i + 1] join with joiners[i] when
// they stay on one line. With newlines, only those break (joined by a space, or by nothing after a
// hyphen or between ideographs); without, spaces and hyphens do.
struct Pieces {
  std::vector<std::string> words;
  std::vector<std::string> joiners;
};

Pieces piecesOf(std::string_view text);

// Every way to break the pieces into at most `maxLines` lines; none when there are too many places
// to break.
std::vector<std::vector<std::string>> arrangements(const Pieces& pieces, std::size_t maxLines);

} // namespace dwe::signs::painter
