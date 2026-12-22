#pragma once

#include <CardDuel.hpp>
#include <CardDuelAi.hpp>
#include <CardDuelCards.hpp>
#include <CardDuelEvents.hpp>
#include <CardDuelState.hpp>
#include <CoreError.hpp>

#include <cstdint>
#include <span>
#include <utility>
#include <vector>

// A duel against the computer: the player decides one side's moves, a DuelAi plays the other's,
// and each move comes back as a beat the screen plays in order.
namespace dwe::game::card_duel {

struct MatchSetup {
  DuelSetup duel;
  // The side the player decides (0 or 1); the computer plays the other.
  std::uint8_t human = 0;
  AiSkill skill;
};

// One move of either side, what it made happen and the duel right after it.
struct MatchBeat {
  Move move;
  DuelEvents events;
  DuelState after;
};

enum class MatchResult : std::uint8_t { Playing, Won, Lost };

// A deck of the pack as one side of a duel.
[[nodiscard]] DuelSide sideOf(const DeckDef& deck);

class Match {
public:
  // Starts the duel and lets the computer play up to the player's first decision.
  [[nodiscard]] static core::Result<Match> start(const CardDuelData& data, const MatchSetup& setup);

  // The player's legal moves; empty once the duel is over.
  [[nodiscard]] std::vector<Move> moves() const;
  // Plays one of the player's legal moves, then the computer's up to the player's next decision.
  core::Result<std::vector<MatchBeat>> play(const Move& move);
  // Gives the duel up: it ends lost.
  void concede();

  // What happened from the shuffle up to the player's first decision.
  [[nodiscard]] std::span<const MatchBeat> opening() const { return opening_; }
  [[nodiscard]] const Duel& duel() const { return duel_; }
  [[nodiscard]] const DuelState& state() const { return duel_.state(); }
  [[nodiscard]] std::uint8_t human() const { return human_; }
  [[nodiscard]] std::uint8_t computer() const { return human_ ^ 1U; }
  [[nodiscard]] MatchResult result() const;

private:
  Match(Duel duel, DuelAi ai, std::uint8_t human)
      : duel_(std::move(duel)), ai_(std::move(ai)), human_(human) {}
  core::Result<void> playComputer(std::vector<MatchBeat>& beats);
  core::Result<void> apply(const Move& move, std::vector<MatchBeat>& beats);

  Duel duel_;
  DuelAi ai_;
  std::uint8_t human_ = 0;
  bool conceded_ = false;
  std::vector<MatchBeat> opening_;
};

} // namespace dwe::game::card_duel
