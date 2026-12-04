#include "LineBreaks.hpp"

#include <dwe/signs/sign_font.hpp>

#include <bit>
#include <cstdint>
#include <utility>

namespace dwe::signs::painter {

namespace {

constexpr std::size_t MostBreaks = 12;

} // namespace

bool isCjk(char32_t codePoint) {
  return (codePoint >= 0x1100 && codePoint <= 0x11FF) ||
         (codePoint >= 0x2E80 && codePoint <= 0x9FFF) ||
         (codePoint >= 0xAC00 && codePoint <= 0xD7AF) ||
         (codePoint >= 0xF900 && codePoint <= 0xFAFF) ||
         (codePoint >= 0xFF00 && codePoint <= 0xFFEF);
}

Pieces piecesOf(std::string_view text) {
  Pieces pieces;
  const auto cut = [&](std::size_t from, std::size_t to, std::string joiner) {
    pieces.words.emplace_back(text.substr(from, to - from));
    pieces.joiners.push_back(std::move(joiner));
  };
  std::size_t start = 0;
  if (text.contains('\n')) {
    for (std::size_t at = text.find('\n'); at != std::string_view::npos;
         at = text.find('\n', start)) {
      const std::vector<char32_t> before = decodeUtf8(text.substr(start, at - start));
      const std::vector<char32_t> after = decodeUtf8(text.substr(at + 1));
      const bool hyphen = !before.empty() && before.back() == U'-';
      const bool ideographs =
          !before.empty() && !after.empty() && isCjk(before.back()) && isCjk(after.front());
      cut(start, at, hyphen || ideographs ? "" : " ");
      start = at + 1;
    }
  } else {
    for (std::size_t at = 1; at + 1 < text.size(); ++at) {
      if (text[at] == ' ') {
        cut(start, at, " ");
        start = at + 1;
      } else if (text[at] == '-' && text[at + 1] != ' ') {
        cut(start, at + 1, "");
        start = at + 1;
      }
    }
  }
  pieces.words.emplace_back(text.substr(start));
  return pieces;
}

std::vector<std::vector<std::string>> arrangements(const Pieces& pieces, std::size_t maxLines) {
  const std::size_t breaks = pieces.joiners.size();
  std::vector<std::vector<std::string>> found;
  if (breaks > MostBreaks) {
    return found;
  }
  for (std::uint32_t mask = 0; mask < (1U << breaks); ++mask) {
    if (std::cmp_greater_equal(std::popcount(mask), maxLines)) {
      continue;
    }
    std::vector<std::string> lines{pieces.words.front()};
    for (std::size_t index = 0; index < breaks; ++index) {
      if ((mask & (1U << index)) != 0U) {
        lines.push_back(pieces.words[index + 1]);
      } else {
        lines.back() += pieces.joiners[index] + pieces.words[index + 1];
      }
    }
    found.push_back(std::move(lines));
  }
  return found;
}

} // namespace dwe::signs::painter
