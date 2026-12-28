#pragma once

#include <CoreMath.hpp>
#include <MapHours.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace dwe::assets {

enum class MapInsectKind : std::uint8_t { Moth, Fly, Butterfly, Dragonfly, Bat };

// A few insects, or bats, that fly round a place, each on its own way. Places and lengths are
// background pixels.
struct MapInsects {
  MapInsectKind kind = MapInsectKind::Butterfly;
  // The middle of where they fly; for moths, their lamp. They stay within `reach` of it.
  glm::vec2 at{0.0F};
  glm::vec2 reach{0.0F};
  std::int32_t count = 1;
  // From wing tip to wing tip; nothing for what its kind has.
  std::optional<float> size{};
  // The view depth, or the pixel of the floor they fly over.
  std::optional<float> depth{};
  std::optional<glm::vec2> foot{};
  PerHour<bool> hours{true, true, true};
  // Each one takes the next; none for those of its kind.
  std::vector<glm::vec3> colours{};
  // Where they sit down: flowers, a wall by the lamp.
  std::vector<glm::vec2> rests{};

  bool operator==(const MapInsects&) const = default;
};

// How many insects a map may have, and how many colours and places to sit a group.
inline constexpr std::int32_t MaxMapInsects = 48;
inline constexpr std::size_t MaxInsectChoices = 12;

} // namespace dwe::assets
