#pragma once

#include <CardDeckShelf.hpp>

#include <cstddef>
#include <optional>
#include <string_view>

#include "CardDeckMenu.hpp"

namespace dwe::app {

// The changes a menu makes to the decks: their cards, their names and which one duels.
class DeckEditor {
public:
  explicit DeckEditor(CardDeckMenu& menu) : menu_{menu}, page_{menu.page_} {}

  // The deck in sight changed: its stacks, and the duels' cards when it is the one in use.
  void changed();
  void showDeck(std::size_t deck);
  void add();
  void remove();
  void complete();
  void use();
  void newDeck();
  void copyDeck();
  void askDelete();
  void deleteDeck();
  void openName();
  void keepName(std::string_view name);
  void close();

private:
  void addDeck(std::optional<std::size_t> made);
  [[nodiscard]] game::card_duel::DeckShelf& shelf();
  [[nodiscard]] game::card_duel::CardCounts& cards();
  // Keeps the cursor of the deck on a card whose stack moved.
  void follow(game::card_duel::CardId card);

  CardDeckMenu& menu_;
  DeckPage& page_;
};

} // namespace dwe::app
