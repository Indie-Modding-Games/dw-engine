#include <WorldChartSearch.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <set>
#include <utility>

namespace dwe::game::world_chart {

namespace {

// The plain letters of U+00C0 to U+017F, one per letter; `*` leaves the letter as it is.
constexpr std::string_view LatinLetters =
    "aaaaaaaceeeeiiiidnooooo*ouuuuy*saaaaaaaceeeeiiiidnooooo*ouuuuy*y"
    "aaaaaaccccccccddddeeeeeeeeeegggggggghhhhiiiiiiiiiiiijjkkklllllll"
    "lllnnnnnnnnnoooooooorrrrrrssssssssttttttuuuuuuuuuuuuwwyyyzzzzzzs";
constexpr char32_t FirstLatin = 0xC0;
constexpr char32_t FirstCombining = 0x300;
constexpr char32_t LastCombining = 0x36F;

struct Range {
  char32_t first;
  char32_t last;
  char32_t toSmall;
};
// The capitals of Greek and Cyrillic, and how far their small letters are.
constexpr std::array<Range, 3> Capitals{Range{0x391, 0x3A9, 32}, Range{0x410, 0x42F, 32},
                                        Range{0x400, 0x40F, 80}};

// The character at the start of a UTF-8 text and its bytes; a broken one counts as one byte.
std::pair<char32_t, std::size_t> firstCharacter(std::string_view text) {
  const auto byte = [text](std::size_t index) { return static_cast<std::uint8_t>(text[index]); };
  const std::uint8_t lead = byte(0);
  const std::size_t length = lead < 0x80 ? 1 : lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : 2;
  if (length == 1 || length > text.size()) {
    return {lead, 1};
  }
  char32_t character = lead & (0xFFU >> (length + 1));
  for (std::size_t i = 1; i < length; ++i) {
    character = (character << 6U) | (byte(i) & 0x3FU);
  }
  return {character, length};
}

std::optional<char> plainLatin(char32_t character) {
  if (character < FirstLatin || character - FirstLatin >= LatinLetters.size()) {
    return std::nullopt;
  }
  const char letter = LatinLetters[character - FirstLatin];
  return letter == '*' ? std::nullopt : std::optional{letter};
}

void appendTwoBytes(std::string& text, char32_t character) {
  text += static_cast<char>(0xC0U | (character >> 6U));
  text += static_cast<char>(0x80U | (character & 0x3FU));
}

} // namespace

std::string foldedText(std::string_view text) {
  std::string folded;
  while (!text.empty()) {
    const auto [character, length] = firstCharacter(text);
    const auto capital = std::ranges::find_if(Capitals, [character](const Range& range) {
      return character >= range.first && character <= range.last;
    });
    if (character < 0x80) {
      const bool upper = character >= 'A' && character <= 'Z';
      folded += static_cast<char>(upper ? character + ('a' - 'A') : character);
    } else if (const auto letter = plainLatin(character)) {
      folded += *letter;
    } else if (capital != Capitals.end()) {
      appendTwoBytes(folded, character + capital->toSmall);
    } else if (character < FirstCombining || character > LastCombining) {
      folded += text.substr(0, length);
    }
    text.remove_prefix(length);
  }
  return folded;
}

std::vector<std::string> searchChart(std::span<const SearchEntry> entries, std::string_view query,
                                     std::size_t most) {
  const std::string wanted = foldedText(query);
  std::vector<std::string> first;
  std::vector<std::string> rest;
  if (wanted.empty()) {
    return first;
  }
  for (const SearchEntry& entry : entries) {
    std::size_t place = std::string::npos;
    for (const std::string& text : entry.texts) {
      place = std::min(place, foldedText(text).find(wanted));
    }
    if (place != std::string::npos) {
      (place == 0 ? first : rest).push_back(entry.id);
    }
  }
  first.append_range(rest);
  first.resize(std::min(first.size(), most));
  return first;
}

std::vector<std::string> lettersAfter(std::span<const SearchEntry> entries,
                                      std::string_view query) {
  const std::string wanted = foldedText(query);
  std::set<std::string> letters;
  const auto collect = [&](std::string_view text) {
    std::size_t place = text.find(wanted);
    while (place != std::string_view::npos && place + wanted.size() < text.size()) {
      const std::string_view rest = text.substr(place + wanted.size());
      letters.emplace(rest.substr(0, firstCharacter(rest).second));
      place = wanted.empty() ? std::string_view::npos : text.find(wanted, place + 1);
    }
  };
  for (const SearchEntry& entry : entries) {
    for (const std::string& text : entry.texts) {
      collect(foldedText(text));
    }
  }
  return {letters.begin(), letters.end()};
}

} // namespace dwe::game::world_chart
