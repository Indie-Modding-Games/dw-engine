#pragma once

#include <dwe/assets/virtual_file_system.hpp>

#include <string>
#include <vector>

namespace dwe::app {

// A species the base game cannot go without, and the first base file that names it.
struct EssentialSpecies {
  std::string species;
  std::string namedBy;

  friend bool operator==(const EssentialSpecies&, const EssentialSpecies&) = default;
};

// The species the base game needs (D11), computed, never written by hand: every species of the
// species table that a file of the game's own packs names in its rules (rules/), maps (map/) or
// story (story/), as a YAML value or a quoted Lua string. Sorted by species.
[[nodiscard]] std::vector<EssentialSpecies>
essentialSpecies(const assets::VirtualFileSystem& files);

} // namespace dwe::app
