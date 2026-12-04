#pragma once

#include <dwe/assets/digimon_table.hpp>
#include <dwe/screens/screen_settings.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/merit_shop.hpp>

#include <cstdint>

#include "MeritShopVisit.hpp"

namespace dwe::app {

// The choices of the open selection: three at first, then yes and cancel.
[[nodiscard]] std::int32_t meritShopChoiceCount(MeritShopPhase phase);
// The rows of the open list: the cards held or the items on offer.
[[nodiscard]] std::int32_t meritShopRowCount(const session::MeritShop& shop,
                                             const MeritShopVisit& visit);

struct MeritShopView {
  const session::MeritShop& shop;
  const session::GameSession* session = nullptr;
  const assets::DigimonTable* species = nullptr;
};

// The merit_shop document's settings for the open visit.
[[nodiscard]] screens::ScreenSettings meritShopSettings(const MeritShopView& view,
                                                        const MeritShopVisit& visit);

} // namespace dwe::app
