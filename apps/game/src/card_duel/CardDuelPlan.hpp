#pragma once

#include <CardDuel.hpp>
#include <CardDuelState.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "CardDuelNotes.hpp"

namespace dwe::app {

enum class CardDuelUse : std::uint8_t { None, Place, EvolveCard, Evolve, Support };

// What a card of the player's hand can do in this stage of the turn, with the moves that do it (the
// stage's skipped steps first).
struct CardDuelCardPlan {
  CardDuelUse use = CardDuelUse::None;
  // Playing it changes something: an evolve card nothing can answer is only thrown away.
  bool useful = false;
  std::vector<game::card_duel::Move> play;
  std::vector<game::card_duel::Move> charge;
  // The creature can evolve into it this turn as things stand.
  bool evolvable = false;
  // What placing it now divides its HP and attacks by.
  std::int32_t divisor = 1;
};

// What follows once the player leaves this stage.
enum class CardDuelGoal : std::uint8_t { None, Evolve, Battle, Support, Strike };

// The player's choices in this stage of the turn, read from the duel by trying its moves on a copy.
struct CardDuelPlan {
  std::array<CardDuelCardPlan, game::card_duel::HandSize> hand;
  std::vector<game::card_duel::Move> redraw;
  // The moves that end the stage; empty when a creature has to be placed first.
  std::vector<game::card_duel::Move> pass;
  CardDuelGoal goal = CardDuelGoal::None;
  bool fromDeck = false;

  [[nodiscard]] bool canCharge() const;
  // Whether something is left to do in the stage besides ending it.
  [[nodiscard]] bool somethingLeft() const;
};

[[nodiscard]] CardDuelPlan planCardDuel(const game::card_duel::Duel& duel, std::uint8_t human);

} // namespace dwe::app
