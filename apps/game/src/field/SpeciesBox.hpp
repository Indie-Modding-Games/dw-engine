#pragma once

#include <optional>
#include <string_view>

#include "field_scene.hpp"

namespace dwe::assets {
struct DigimonTable;
} // namespace dwe::assets

namespace dwe::app {

// The box of a species in the species table, or nothing when the table or the species is missing.
[[nodiscard]] std::optional<FieldScene::SpeciesBox> speciesBoxOf(const assets::DigimonTable* table,
                                                                 std::string_view species);

} // namespace dwe::app
