#pragma once

#include <optional>
#include <string_view>

namespace dwe::assets {
struct DigimonTable;
} // namespace dwe::assets

namespace dwe::app {

// The box of a species in the species table, which says whether its entity shows on screen.
struct SpeciesBox {
  float radius = 0.0F;
  float height = 0.0F;
};

// The box of a species in the species table, or nothing when the table or the species is missing.
[[nodiscard]] std::optional<SpeciesBox> speciesBoxOf(const assets::DigimonTable* table,
                                                     std::string_view species);

} // namespace dwe::app
