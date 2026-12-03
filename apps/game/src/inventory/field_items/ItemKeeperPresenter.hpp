#pragma once

#include <dwe/assets/digimon_table.hpp>
#include <dwe/screens/screen_settings.hpp>
#include <dwe/session/item_keeper.hpp>

#include <cstdint>
#include <optional>

#include "ItemKeeperVisit.hpp"

namespace dwe::app {

[[nodiscard]] std::int32_t keeperRowCount(const session::ItemKeeper& keeper,
                                          session::KeeperSide side);
[[nodiscard]] std::optional<session::KeeperRow>
keeperRowAt(const session::ItemKeeper& keeper, session::KeeperSide side, std::int32_t index);
// The item_keeper document's settings for the open visit.
[[nodiscard]] screens::ScreenSettings itemKeeperSettings(const session::ItemKeeper& keeper,
                                                         const assets::DigimonTable* species,
                                                         const ItemKeeperVisit& visit);

} // namespace dwe::app
