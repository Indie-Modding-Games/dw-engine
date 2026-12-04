#pragma once

#include <compare>
#include <cstdint>

namespace dwe::species {

// A species of the catalog by its place in it (D12): the game turns each id into a handle once,
// when it loads, so it never compares texts while it plays. A handle is valid only for the
// catalog that gave it.
struct SpeciesHandle {
  std::uint32_t value = 0;

  friend bool operator==(SpeciesHandle, SpeciesHandle) = default;
  friend auto operator<=>(SpeciesHandle, SpeciesHandle) = default;
};

} // namespace dwe::species
