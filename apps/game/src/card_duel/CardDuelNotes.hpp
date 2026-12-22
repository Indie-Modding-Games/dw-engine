#pragma once

#include <CardDuelMatch.hpp>
#include <CardDuelState.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <span>
#include <utility>

namespace dwe::app {

// What a page before the player's next choice tells: a move of the computer, a battle's outcome,
// or the stage of the turn that starts.
enum class CardDuelNoteKind : std::uint8_t {
  RivalRedrew,
  RivalPlaced,
  RivalCharged,
  RivalEvolved,
  RivalSupport,
  YouEvolved,
  SupportFailed,
  Strike,
  Knockout,
  Revived,
  Over,
  Stage,
  RivalTurn,
};

// The three parts of a turn as the table shows them, each some phases of the duel.
enum class CardDuelStage : std::uint8_t { Prepare, Evolve, Battle, Over };

[[nodiscard]] CardDuelStage stageOf(game::card_duel::Phase phase);

// One page: what happened, by whom (0 the player, 1 the computer), with which card id (-1 none)
// and a number, over the board as that move left it. In a battle's pages `first` is who strikes
// first and `lost` the HP each side has just lost.
struct CardDuelNote {
  CardDuelNoteKind kind = CardDuelNoteKind::Over;
  std::uint8_t side = 0;
  std::int32_t card = -1;
  std::int32_t value = 0;
  std::int8_t first = -1;
  std::array<std::int32_t, 2> lost{};
  game::card_duel::DuelState board;
};

// The pages to read before the player's next choice, in order.
class CardDuelPages {
public:
  // Adds the pages of these beats; `before` is the duel right before the first of them.
  void add(const game::card_duel::DuelState& before,
           std::span<const game::card_duel::MatchBeat> beats, std::uint8_t human);
  // Adds the page that opens the stage the duel is at, once per stage and turn.
  void openStage(const game::card_duel::DuelState& state);
  void turn() { notes_.pop_front(); }

  // The page shown, if any.
  [[nodiscard]] const CardDuelNote* first() const {
    return notes_.empty() ? nullptr : &notes_.front();
  }
  [[nodiscard]] std::size_t left() const { return notes_.size(); }

private:
  std::deque<CardDuelNote> notes_;
  std::pair<std::uint32_t, CardDuelStage> opened_{0, CardDuelStage::Over};
};

// The id of a card of a player's deck, or -1.
[[nodiscard]] std::int32_t cardIdOf(const game::card_duel::DuelState& board, std::uint8_t player,
                                    game::card_duel::CardRef card);

} // namespace dwe::app
