#pragma once

#include <cstdint>
#include <string>

namespace dwe::species {

// What became of a species or an edge that could not load as it is (D11), for the load report.
enum class CatalogNoteKind : std::uint8_t {
  // An edge left out because one of its ends is not installed.
  Pruned,
  // A species folder left out: it does not read, or needs a species that is not there.
  Disabled,
  // Two species declare the same edge differently: the one that loads later wins.
  Conflict,
  // A saved partner whose species is not installed, played by the last installed form of its line.
  Fallback,
  // A species' sound file that does not play, or a `like` that names no base species: the borrowed
  // or the generic sound plays instead.
  Sound,
};

struct CatalogNote {
  CatalogNoteKind kind = CatalogNoteKind::Pruned;
  std::string what{};
  std::string why{};

  friend bool operator==(const CatalogNote&, const CatalogNote&) = default;
};

} // namespace dwe::species
