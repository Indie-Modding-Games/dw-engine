#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

namespace dwe::assets {

// What something of a map's layers goes with: sprites of the map's objects, by their place in the
// map's list, and triggers of the story.
struct MapTie {
  // Shown only while this one would be.
  std::optional<std::size_t> object{};
  // Shown only while this one is hidden.
  std::optional<std::size_t> unless{};
  // Shown only once this trigger is set.
  std::optional<std::int32_t> after{};
  // Shown only until this one is.
  std::optional<std::int32_t> before{};

  bool operator==(const MapTie&) const = default;
};

} // namespace dwe::assets
