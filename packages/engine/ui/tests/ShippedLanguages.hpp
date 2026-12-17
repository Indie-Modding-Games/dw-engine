#pragma once

#include <array>
#include <cstddef>
#include <string_view>
#include <vector>

namespace dwe::ui::testlang {

// The languages the game pack ships: the ones the tests of fit and prompts go through.
inline constexpr std::array<std::string_view, 27> ShippedLanguages{
    "en", "es", "pt", "fr", "de", "ru",  "zh",    "ko", "ja", "it", "ca", "id", "zh_hant", "uk",
    "vi", "pl", "nl", "tr", "ms", "fil", "pt_pt", "sv", "da", "nb", "fi", "el", "sr"};

// Every parts-th shipped language from the part-th (from 0): a case over every language takes
// minutes, so it is split in cases of one part each, which ctest's slices run side by side.
inline std::vector<std::string_view> shippedLanguagesPart(std::size_t part, std::size_t parts) {
  std::vector<std::string_view> languages;
  for (std::size_t index = part; index < ShippedLanguages.size(); index += parts) {
    languages.push_back(ShippedLanguages[index]);
  }
  return languages;
}

} // namespace dwe::ui::testlang
