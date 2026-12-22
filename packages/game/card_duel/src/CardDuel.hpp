#pragma once

#include <CardDuelCards.hpp>
#include <CardDuelEvents.hpp>
#include <CardDuelState.hpp>
#include <CoreError.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

// A card duel: the turn machine of the original's duel loop, driven by moves (one decision each)
// that return what happened as events. Seed, decks and moves replay the same duel.
namespace dwe::game::card_duel {

enum class MoveKind : std::uint8_t {
  KeepHand,
  Redraw,
  Place,
  ChargePoints,
  PlayEvolveCard,
  CancelEvolveCard,
  Evolve,
  Attack,
  Support,
  SupportFromDeck,
  Skip,
};

// `index` is a hand card (the player's deck position) or, for Attack, the attack slot.
struct Move {
  MoveKind kind = MoveKind::Skip;
  std::uint8_t player = 0;
  std::int8_t index = NoCard;

  bool operator==(const Move&) const = default;
};

struct DuelSide {
  std::array<CardId, DeckSize> deck{};
  CpuStyle style;
  std::vector<CardId> partners;
  // The pack's deck it plays with, or none for a deck of the player's own.
  std::optional<std::uint16_t> deckId = std::nullopt;
};

struct DuelSetup {
  std::uint64_t seed = 0;
  DuelRules rules;
  std::array<DuelSide, 2> sides;
  // Who plays first; rolled from the seed when empty.
  std::optional<std::uint8_t> firstPlayer;
};

// Whose decision the duel waits for and of what kind; in the attack phase both players choose.
struct PendingDecision {
  Phase phase = Phase::Over;
  std::uint8_t player = 0;
};

class Duel {
public:
  // Shuffles both decks and plays up to the first decision.
  [[nodiscard]] static core::Result<Duel> start(const CardDuelData& data, const DuelSetup& setup,
                                                DuelEvents* events = nullptr);
  // Starts the duel again and applies every move in order.
  [[nodiscard]] static core::Result<Duel> replay(const CardDuelData& data, const DuelSetup& setup,
                                                 std::span<const Move> moves);

  // Applies one legal move and plays on up to the next decision.
  core::Result<DuelEvents> apply(const Move& move);

  [[nodiscard]] std::vector<Move> legalMoves() const;
  [[nodiscard]] PendingDecision pending() const;
  [[nodiscard]] bool over() const { return state_.phase == Phase::Over; }
  [[nodiscard]] const DuelState& state() const { return state_; }
  [[nodiscard]] const DuelSetup& setup() const { return setup_; }
  [[nodiscard]] std::span<const Move> moves() const { return moves_; }

private:
  DuelSetup setup_;
  DuelState state_;
  std::vector<Move> moves_;
};

} // namespace dwe::game::card_duel
