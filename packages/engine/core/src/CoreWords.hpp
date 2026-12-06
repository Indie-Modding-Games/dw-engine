#pragma once

#include <ranges>
#include <string_view>
#include <vector>

namespace dwe::core {

// The words of a text, split at spaces; a run of spaces makes no empty word.
inline std::vector<std::string_view> wordsOf(std::string_view text) {
  std::vector<std::string_view> words;
  for (const auto word : std::views::split(text, ' ')) {
    if (!std::ranges::empty(word)) {
      words.emplace_back(std::ranges::begin(word), std::ranges::end(word));
    }
  }
  return words;
}

} // namespace dwe::core
