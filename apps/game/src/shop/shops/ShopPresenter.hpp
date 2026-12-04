#pragma once

#include <dwe/screens/screen_settings.hpp>
#include <dwe/session/shop_counter.hpp>

#include <cstdint>
#include <vector>

#include "ShopFlow.hpp"
#include "ShopVisit.hpp"

namespace dwe::app {

// The rows of the list the visit shows: the stock to buy or the bag's items to sell.
[[nodiscard]] std::vector<ShopRow> shopRows(const session::ShopCounter& shop, ShopMode mode);
// The most of the picked item the amount box allows: what the money buys, or the stack to sell.
[[nodiscard]] std::int32_t shopMostAmount(const ShopScreenDesc& desc, const ShopVisit& visit);
// The shop_menu document's settings for the visit.
[[nodiscard]] screens::ScreenSettings shopSettings(const ShopScreenDesc& desc,
                                                   const ShopVisit& visit);

} // namespace dwe::app
