#pragma once

#include <dwe/assets/digimon_table.hpp>
#include <dwe/screens/screen_settings.hpp>
#include <dwe/session/card_shop.hpp>

#include <optional>
#include <vector>

#include "CardShopMenu.hpp"

namespace dwe::app {

// The rows of the open list: the day's stock, the cards held to sell or the packs' cards.
[[nodiscard]] std::vector<CardShopRow> cardShopRows(const session::CardShop& shop,
                                                    const CardShopMenu& menu);
[[nodiscard]] std::optional<CardShopRow> currentCardShopRow(const session::CardShop& shop,
                                                            const CardShopMenu& menu);
// The card_shop document's settings for the open menu.
[[nodiscard]] screens::ScreenSettings cardShopSettings(const session::CardShop& shop,
                                                       const assets::DigimonTable* species,
                                                       const CardShopMenu& menu);

} // namespace dwe::app
