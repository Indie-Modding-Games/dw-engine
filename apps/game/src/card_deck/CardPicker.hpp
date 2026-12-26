#pragma once

#include <CardDeckShelf.hpp>

#include <cstddef>

#include "CardDeckMenu.hpp"

namespace dwe::app {

// Which card owned is chosen in a menu, and the filters and pages they show in.
class CardPicker {
public:
  explicit CardPicker(CardDeckMenu& menu) : menu_{menu}, page_{menu.page_} {}

  void filter();
  // Chooses a card owned and brings its row in sight.
  void chooseCard(std::size_t card);
  // Shows the cards from a row on, with the cursor at the same place of the page.
  void turnPage(std::size_t firstCard);
  void showCard(game::card_duel::CardId card);
  // Presses a filter: a type or the support cards on and off, the next level or the next order.
  void pressFilter(std::size_t filter);

private:
  CardDeckMenu& menu_;
  DeckPage& page_;
};

} // namespace dwe::app
