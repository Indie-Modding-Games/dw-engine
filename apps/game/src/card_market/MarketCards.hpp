#pragma once

#include <CardMarketRules.hpp>

#include <cstdint>
#include <vector>

namespace dwe::app {

class CardMarketMenu;

// A card as the menu shows it: one of the card pack's, or of the original's.
struct ShownCard {
  std::int32_t card = -1;
  bool original = false;
  game::card_market::Rarity rarity = game::card_market::Rarity::C;
  std::int32_t copies = 0;
  std::int32_t count = 0;
  std::int32_t bits = 0;
  bool isNew = false;
  bool shiny = false;
  bool featured = false;
  bool marked = false;
};

// The cards of the menu's view: the featured one, those of a pack or of an order (the best first),
// the spares shown, an album page or the card up close.
[[nodiscard]] std::vector<ShownCard> shownCards(const CardMarketMenu& menu);
// The same for the view behind a card up close.
[[nodiscard]] std::vector<ShownCard> listedCards(const CardMarketMenu& menu);

} // namespace dwe::app
