#include "world_map/WorldMapSkin.hpp"

#include <CoreNumberText.hpp>

#include <array>
#include <charconv>
#include <cstdint>
#include <ranges>
#include <span>
#include <vector>

namespace dwe::app {

namespace {

constexpr std::size_t Colours = 5;
constexpr std::size_t Numbers = 3;

template <typename Number, typename... Base>
std::optional<Number> numberOf(std::string_view word, Base... base) {
  Number number{};
  const char* const end = word.data() + word.size();
  const auto read = [&] {
    if constexpr (sizeof...(Base) > 0) {
      return std::from_chars(word.data(), end, number, base...);
    } else {
      return core::fromChars(word.data(), end, number);
    }
  }();
  return read.ec == std::errc{} && read.ptr == end ? std::optional{number} : std::nullopt;
}

// rrggbbaa.
std::optional<glm::vec4> colourOf(std::string_view word) {
  constexpr int Hexadecimal = 16;
  constexpr float Most = 255.0F;
  const auto bits = word.size() == 8 ? numberOf<std::uint32_t>(word, Hexadecimal) : std::nullopt;
  if (!bits) {
    return std::nullopt;
  }
  const auto part = [&](unsigned shift) {
    return static_cast<float>((*bits >> shift) & 0xFFU) / Most;
  };
  return glm::vec4{part(24), part(16), part(8), part(0)};
}

} // namespace

std::optional<WorldMapSkin> worldMapSkinOf(std::string_view report) {
  std::vector<std::string_view> words;
  for (const auto word : std::views::split(report, ' ')) {
    words.emplace_back(word);
  }
  if (words.size() != Colours + Numbers) {
    return std::nullopt;
  }
  WorldMapSkin skin;
  WorldMapLook& look = skin.look;
  const std::array colours{&look.accent, &look.ring, &look.road, &look.roadEdge, &look.sea};
  for (std::size_t i = 0; i < Colours; ++i) {
    const auto colour = colourOf(words[i]);
    if (!colour) {
      return std::nullopt;
    }
    *colours.at(i) = *colour;
  }
  const std::array numbers{&look.saturation, &look.contrast, &skin.textSize};
  for (std::size_t i = 0; i < Numbers; ++i) {
    const auto number = numberOf<float>(words[Colours + i]);
    if (!number) {
      return std::nullopt;
    }
    *numbers.at(i) = *number;
  }
  return skin;
}

} // namespace dwe::app
