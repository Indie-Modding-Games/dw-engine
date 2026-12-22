#pragma once

#include <CardDuelCards.hpp>
#include <CardDuelMatch.hpp>
#include <CoreError.hpp>

#include <optional>
#include <string_view>
#include <vector>

#include "CardDuelChoices.hpp"
#include "CardDuelCommand.hpp"
#include "CardDuelNotes.hpp"
#include "CardDuelQuestion.hpp"

namespace dwe::app {

// A card duel against the computer as the screen plays it: the match, the pages its moves made
// (what the computer did and the battles, each over the board as it was), the player's choices with
// the cursor on one, and the question over them.
class CardDuelPlay {
public:
  core::Result<void> start(const game::card_duel::CardDuelData& data,
                           const game::card_duel::MatchSetup& setup);
  // up, down, left, right, confirm, cancel, next (end the stage), charge, redraw and leave,
  // card:<slot> (a click) and attack:<slot>; true once the duel is to close (left, or over and
  // seen).
  bool act(std::string_view action);

  [[nodiscard]] const game::card_duel::Match* match() const { return match_ ? &*match_ : nullptr; }
  [[nodiscard]] game::card_duel::MatchResult result() const;
  [[nodiscard]] const CardDuelPages& pages() const { return pages_; }
  // The board shown: the page's, else the duel's now.
  [[nodiscard]] const game::card_duel::DuelState* board() const;
  // Whether the player is choosing: no page, no question and the duel goes on.
  [[nodiscard]] bool choosing() const;
  // Whether cancel takes back an evolve card on the table.
  [[nodiscard]] bool canGoBack() const;
  [[nodiscard]] const CardDuelChoices& choices() const { return choices_; }
  [[nodiscard]] const CardDuelQuestion& question() const { return question_; }

private:
  bool settle(CardDuelAsk agreed);
  void choose(const CardDuelCommand& command);
  void confirm();
  void attack(int slot);
  void next();
  void play(std::vector<game::card_duel::Move> moves);

  std::optional<game::card_duel::Match> match_;
  CardDuelPages pages_;
  CardDuelChoices choices_;
  CardDuelQuestion question_;
};

} // namespace dwe::app
