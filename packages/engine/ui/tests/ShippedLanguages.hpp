#pragma once

#include <array>
#include <string_view>

namespace dwe::ui::testlang {

// The languages the game pack ships: the ones the tests of fit and prompts go through.
inline constexpr std::array<std::string_view, 27> ShippedLanguages{
    "en", "es", "pt", "fr", "de", "ru",  "zh",    "ko", "ja", "it", "ca", "id", "zh_hant", "uk",
    "vi", "pl", "nl", "tr", "ms", "fil", "pt_pt", "sv", "da", "nb", "fi", "el", "sr"};

} // namespace dwe::ui::testlang
