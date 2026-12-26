#pragma once

#include <cstddef>
#include <optional>

namespace dwe::assets {

// The sprites of the map's objects that something of its layers goes with, by their place in the
// map's list.
struct MapTie {
  // Shown only while this one would be.
  std::optional<std::size_t> object{};
  // Shown only while this one is hidden.
  std::optional<std::size_t> unless{};

  bool operator==(const MapTie&) const = default;
};

} // namespace dwe::assets
