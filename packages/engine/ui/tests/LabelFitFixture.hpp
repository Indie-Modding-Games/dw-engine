#pragma once

// What the tests of the labels' fit share: the skins and languages they go through, a screen with a
// language's texts, the texts themselves and the overflows a screen reports.

#include <TestSupportUserAssets.hpp>
#include <Ui.hpp>
#include <UiMinimap.hpp>
#include <UiTextFont.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <ranges>
#include <regex>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "game_pack_fixture.hpp"

namespace dwe::ui::labelfit {

using fixture::Screen;

inline constexpr std::array<std::string_view, 4> Skins{"original", "modern", "pixel", "devvago"};
inline constexpr std::array<std::string_view, 9> Languages{"en", "es", "pt", "fr", "de",
                                                           "ru", "zh", "ko", "ja"};

inline std::filesystem::path translationTexts(std::string_view language) {
  return std::filesystem::path{DWE_GAME_PACK}.parent_path() /
         std::format("{}-translation", language) / "text" / language;
}

inline std::string fileText(const std::filesystem::path& path) {
  std::ifstream stream{path, std::ios::binary};
  return {std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{}};
}

// With `font`, the original's font from the user's extracted content (DWE_CONTENT), when there is
// one: its letters are wider than the fallback's.
inline std::unique_ptr<Screen> screenIn(std::string_view document, std::string_view language,
                                        bool font = false) {
  const std::filesystem::path texts = translationTexts(language);
  const std::optional<std::filesystem::path> content =
      font ? dwe::test_support::userContent() : std::nullopt;
  return std::make_unique<Screen>(
      document, language, [&texts, &content, language](assets::MemoryFileSystem& memory) {
        if (content) {
          for (const std::string_view file : {"main.png", "main_meta.yaml"}) {
            memory.addFile(std::filesystem::path{"packs/base/font"} / file,
                           fileText(*content / "base" / "font" / file));
          }
        }
        if (!std::filesystem::is_directory(texts)) {
          return;
        }
        for (const auto& entry : std::filesystem::directory_iterator{texts}) {
          memory.addFile(std::filesystem::path{"packs/base/text"} / language /
                             entry.path().filename(),
                         fileText(entry.path()));
        }
      });
}

struct Text {
  std::string key;
  std::string value;
};

inline std::vector<Text> textsOf(std::string_view language, std::string_view prefix) {
  std::vector<Text> found;
  const std::filesystem::path main = translationTexts(language) / "main.yaml";
  if (!std::filesystem::exists(main)) {
    return found;
  }
  const std::regex line{R"re(^"([^"]+)": "(.*)"\s*$)re"};
  std::ifstream stream{main};
  std::string text;
  while (std::getline(stream, text)) {
    std::smatch match;
    if (std::regex_match(text, match, line) && match[1].str().starts_with(prefix)) {
      found.push_back({.key = "main." + match[1].str(), .value = match[2].str()});
    }
  }
  return found;
}

inline std::vector<Text> longestTexts(std::string_view language, std::string_view prefix,
                                      std::size_t count) {
  std::vector<Text> found = textsOf(language, prefix);
  std::ranges::sort(found, [](const Text& left, const Text& right) {
    return left.value.size() > right.value.size();
  });
  if (found.size() > count) {
    found.resize(count);
  }
  return found;
}

inline std::size_t longestWord(std::string_view text) {
  std::size_t longest = 0;
  for (const auto word : std::views::split(text, ' ')) {
    longest = std::max(longest, static_cast<std::size_t>(std::ranges::distance(word)));
  }
  return longest;
}

inline std::optional<Text> textWithLongestWord(std::string_view language, std::string_view prefix) {
  const std::vector<Text> found = textsOf(language, prefix);
  const auto most =
      std::ranges::max_element(found, {}, [](const Text& text) { return longestWord(text.value); });
  return most == found.end() ? std::nullopt : std::optional<Text>{*most};
}

inline bool namesDiscText(const std::string& text) {
  static const std::regex key{R"([a-z0-9_]+\.[a-z0-9_]+\.[0-9]{4})"};
  return std::regex_search(text, key);
}

inline std::vector<UiInspection::TextOverflow> overflowsOf(const UiInspection& ui,
                                                           std::string_view document) {
  std::vector<UiInspection::TextOverflow> found = ui.overflowingTexts();
  std::erase_if(found, [document](const UiInspection::TextOverflow& overflow) {
    return overflow.document != document || namesDiscText(overflow.text);
  });
  for (const UiInspection::TextOverflow& overflow : found) {
    MESSAGE(overflow.document << ": " << overflow.element << " '" << overflow.text << "' "
                              << overflow.box << " by " << overflow.overflow << " dp");
  }
  return found;
}

inline bool apart(const Ui::Rect& one, const Ui::Rect& other) {
  return one.right <= other.left || other.right <= one.left || one.bottom <= other.top ||
         other.bottom <= one.top;
}

inline bool inside(const Ui::Rect& inner, const Ui::Rect& outer) {
  constexpr float Tolerance = 0.5F;
  return inner.left >= outer.left - Tolerance && inner.top >= outer.top - Tolerance &&
         inner.right <= outer.right + Tolerance && inner.bottom <= outer.bottom + Tolerance;
}

} // namespace dwe::ui::labelfit
