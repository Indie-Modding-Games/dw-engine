#pragma once

#include <CardTable.hpp>

#include <cstdint>

namespace dwe::game::inventory::testing {

// A card of the tests' made-up tables: no species, picture or name of its own.
inline assets::CardEntry testCard(std::int32_t index, std::int32_t rarity,
                                  std::int32_t meritValue = 0) {
  return {.index = index,
          .digimon = {},
          .rarity = rarity,
          .meritValue = meritValue,
          .iconPalette = {},
          .name = {},
          .icon = {}};
}

} // namespace dwe::game::inventory::testing
