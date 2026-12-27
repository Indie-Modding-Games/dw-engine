#pragma once

#include <CardDuelCards.hpp>
#include <CoreError.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "CardDuelLesson.hpp"
#include "CardDuelPanel.hpp"
#include "CardDuelPlay.hpp"

namespace dwe::app {

enum class CardDuelView : std::uint8_t { Closed, Duel, Deck, Guide };

using CardDuelCards = std::array<game::card_duel::CardId, game::card_duel::DeckSize>;

// A deck shown card by card, with the cursor on one.
struct CardDuelDeck {
  CardDuelCards cards{};
  std::size_t cursor = 0;
};

// What covers the table: the card panel, the duel's menu and How to play.
struct CardDuelCovers {
  CardDuelPanel panel;
  CardDuelMenu menu;
  bool guide = false;
  // The UI draws How to play (CardDuelTable::guideReady).
  bool guideKnown = false;
};

// The card duel the screen shows, without the UI: a duel against the computer (play()), a deck
// shown card by card or How to play, and over the first two the card panel; over the duel, its
// menu, How to play and the lesson's lines too. Every button goes through act().
class CardDuelTable {
public:
  core::Result<void> start(const game::card_duel::CardDuelData& data,
                           const game::card_duel::MatchSetup& setup,
                           const game::card_duel::CardLesson* lesson = nullptr);
  void showDeck(const game::card_duel::CardDuelData& data, const CardDuelCards& deck);
  void showGuide(const game::card_duel::CardDuelData& data);
  // The UI draws How to play: the duel's menu gets its entry, and it opens now over a duel that is
  // the player's first.
  void guideReady(bool first);
  void close();
  // The duel's own actions (CardDuelPlay::act), and view or menu (the card panel),
  // look:<zone>:<side> (the panel on that card) and entry:<n> (the duel's menu). Over the panel the
  // arrows turn the cards and confirm or cancel close it; cancel over the free table opens the
  // duel's menu. The UI turns the pages of How to play: any action that gets here closes it.
  void act(std::string_view action);

  // The duel's own keys act on the table: no menu, question, card panel or How to play covers it.
  [[nodiscard]] bool tableHasKeys() const;

  [[nodiscard]] CardDuelView view() const { return view_; }
  [[nodiscard]] const game::card_duel::CardDuelData* data() const { return data_; }
  [[nodiscard]] const CardDuelPlay& play() const { return play_; }
  [[nodiscard]] const CardDuelDeck& deck() const { return deck_; }
  [[nodiscard]] const CardDuelCovers& over() const { return over_; }
  // The lesson of this duel, if it teaches.
  [[nodiscard]] const CardDuelLesson* lesson() const { return lesson_ ? &*lesson_ : nullptr; }

private:
  void actInDuel(std::string_view action);

  CardDuelView view_ = CardDuelView::Closed;
  const game::card_duel::CardDuelData* data_ = nullptr;
  CardDuelPlay play_;
  CardDuelDeck deck_;
  CardDuelCovers over_;
  std::optional<CardDuelLesson> lesson_;
};

} // namespace dwe::app
