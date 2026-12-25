#pragma once

#include <CardDuelCards.hpp>
#include <CoreError.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "CardDuelPanel.hpp"
#include "CardDuelPlay.hpp"

namespace dwe::app {

enum class CardDuelView : std::uint8_t { Closed, Duel, Deck };

using CardDuelCards = std::array<game::card_duel::CardId, game::card_duel::DeckSize>;

// A deck shown card by card, with the cursor on one.
struct CardDuelDeck {
  CardDuelCards cards{};
  std::size_t cursor = 0;
};

// The card duel the screen shows, without the UI: a duel against the computer (play()), or a deck
// shown card by card, and over either the card panel; over the duel, its menu too. Every button
// goes through act().
class CardDuelTable {
public:
  core::Result<void> start(const game::card_duel::CardDuelData& data,
                           const game::card_duel::MatchSetup& setup);
  void showDeck(const game::card_duel::CardDuelData& data, const CardDuelCards& deck);
  void close();
  // The duel's own actions (CardDuelPlay::act), and view or menu (the card panel),
  // look:<zone>:<side> (the panel on that card) and entry:<n> (the duel's menu). Over the panel the
  // arrows turn the cards and confirm or cancel close it; cancel over the free table opens the
  // duel's menu.
  void act(std::string_view action);

  // The duel's own keys act on the table: no menu, question or card panel covers it.
  [[nodiscard]] bool tableHasKeys() const;

  [[nodiscard]] CardDuelView view() const { return view_; }
  [[nodiscard]] const game::card_duel::CardDuelData* data() const { return data_; }
  [[nodiscard]] const CardDuelPlay& play() const { return play_; }
  [[nodiscard]] const CardDuelDeck& deck() const { return deck_; }
  [[nodiscard]] const CardDuelPanel& panel() const { return panel_; }
  [[nodiscard]] const CardDuelMenu& menu() const { return menu_; }

private:
  void actInDeck(std::string_view action);
  void actInDuel(std::string_view action);

  CardDuelView view_ = CardDuelView::Closed;
  const game::card_duel::CardDuelData* data_ = nullptr;
  CardDuelPlay play_;
  CardDuelDeck deck_;
  CardDuelPanel panel_;
  CardDuelMenu menu_;
};

} // namespace dwe::app
