#include "CardDuelNotes.hpp"

#include <CardDuelEffects.hpp>

#include <algorithm>
#include <optional>
#include <utility>

namespace dwe::app {
namespace {

namespace duel = game::card_duel;
using duel::EventKind;

constexpr std::int32_t CrashHp = 10;

// The page an event of the computer's (or a battle's) makes; none for what the board shows alone.
std::optional<CardDuelNoteKind> noteKindOf(const duel::DuelEvent& event, bool mine) {
  switch (event.kind) {
  case EventKind::TurnStarted:
    return mine ? std::nullopt : std::optional{CardDuelNoteKind::RivalTurn};
  case EventKind::Redrew:
    return mine ? std::nullopt : std::optional{CardDuelNoteKind::RivalRedrew};
  case EventKind::Placed:
    return mine ? std::nullopt : std::optional{CardDuelNoteKind::RivalPlaced};
  case EventKind::PointsCharged:
    return mine ? std::nullopt : std::optional{CardDuelNoteKind::RivalCharged};
  case EventKind::Evolved:
    return mine ? CardDuelNoteKind::YouEvolved : CardDuelNoteKind::RivalEvolved;
  case EventKind::SupportPlayed:
    return mine ? std::nullopt : std::optional{CardDuelNoteKind::RivalSupport};
  case EventKind::SupportRan:
    return event.value == 1 || event.value == 2 ? std::optional{CardDuelNoteKind::SupportFailed}
                                                : std::nullopt;
  case EventKind::Strike:
    return CardDuelNoteKind::Strike;
  case EventKind::Knockout:
    return CardDuelNoteKind::Knockout;
  case EventKind::Revived:
    return CardDuelNoteKind::Revived;
  case EventKind::DuelOver:
    return CardDuelNoteKind::Over;
  default:
    return std::nullopt;
  }
}

// The board of a battle's pages: the creatures as they fight, each strike taking its HP, until the
// turn after it starts.
class BattleBoard {
public:
  BattleBoard(const duel::DuelState& before, const duel::MatchBeat& beat) {
    for (const duel::DuelEvent& event : beat.events) {
      if (event.kind == EventKind::Strike) {
        first_ = strikesLeft_ == 0 ? static_cast<std::int8_t>(event.player) : first_;
        ++strikesLeft_;
      }
    }
    if (strikesLeft_ > 0) {
      scene_ = duel::battleScene(before, beat.move);
    }
  }

  void follow(const duel::DuelEvent& event) {
    lost_ = {};
    if (!scene_) {
      return;
    }
    switch (event.kind) {
    case EventKind::Strike:
      strike(event);
      break;
    case EventKind::Revived:
      scene_->player(event.player).fighter.hp = event.value;
      break;
    case EventKind::TurnEnded:
    case EventKind::DuelOver:
      scene_.reset();
      first_ = -1;
      break;
    default:
      break;
    }
  }

  [[nodiscard]] const duel::DuelState* scene() const { return scene_ ? &*scene_ : nullptr; }
  [[nodiscard]] std::int8_t first() const { return first_; }
  [[nodiscard]] std::int32_t lost(std::uint8_t player) const { return lost_.at(player); }

private:
  void strike(const duel::DuelEvent& event) {
    duel::Fighter& striker = scene_->player(event.player).fighter;
    duel::Fighter& struck = scene_->player(event.player ^ 1U).fighter;
    lost_.at(event.player ^ 1U) = std::min(struck.hp, event.value);
    if (--strikesLeft_ == 0) {
      striker.hp = striker.hpAfterBattle;
      struck.hp = struck.hpAfterBattle;
      return;
    }
    striker.hp = striker.flags.crash ? CrashHp : striker.hp;
    if (striker.flags.eatUp) {
      striker.hp = std::min(striker.hp + std::min(struck.hp, event.value), scene_->rules.statCap);
    }
    struck.hp = std::max(struck.hp - event.value, 0);
  }

  std::optional<duel::DuelState> scene_;
  std::array<std::int32_t, 2> lost_{};
  int strikesLeft_ = 0;
  std::int8_t first_ = -1;
};

} // namespace

CardDuelStage stageOf(duel::Phase phase) {
  switch (phase) {
  case duel::Phase::Redraw:
  case duel::Phase::Place:
  case duel::Phase::ChargePoints:
    return CardDuelStage::Prepare;
  case duel::Phase::PlayEvolveCard:
  case duel::Phase::EvolveTarget:
  case duel::Phase::Evolve:
    return CardDuelStage::Evolve;
  case duel::Phase::Attack:
  case duel::Phase::DefenderSupport:
  case duel::Phase::AttackerSupport:
    return CardDuelStage::Battle;
  case duel::Phase::Over:
    break;
  }
  return CardDuelStage::Over;
}

std::int32_t cardIdOf(const duel::DuelState& board, std::uint8_t player, duel::CardRef card) {
  if (card == duel::NoCard) {
    return -1;
  }
  return board.player(player).deck.at(static_cast<std::size_t>(card));
}

void CardDuelPages::add(const duel::DuelState& before, std::span<const duel::MatchBeat> beats,
                        std::uint8_t human) {
  const auto sideOf = [human](std::uint8_t player) {
    return static_cast<std::uint8_t>(player == human ? 0 : 1);
  };
  const auto rival = static_cast<std::uint8_t>(human ^ 1U);
  const duel::DuelState* last = &before;
  for (const duel::MatchBeat& beat : beats) {
    BattleBoard battle{*last, beat};
    for (const duel::DuelEvent& event : beat.events) {
      battle.follow(event);
      const auto kind = noteKindOf(event, event.player == human);
      if (!kind) {
        continue;
      }
      const std::int8_t first = battle.first();
      notes_.push_back(
          {.kind = *kind,
           .side = sideOf(event.player),
           .card = cardIdOf(beat.after, event.player, event.card),
           .value = event.value,
           .first = first < 0 ? first
                              : static_cast<std::int8_t>(sideOf(static_cast<std::uint8_t>(first))),
           .lost = {battle.lost(human), battle.lost(rival)},
           .board = battle.scene() != nullptr ? *battle.scene() : beat.after});
    }
    last = &beat.after;
  }
}

void CardDuelPages::openStage(const duel::DuelState& state) {
  const std::pair now{state.turn, stageOf(state.phase)};
  if (now == opened_ || now.second == CardDuelStage::Over) {
    return;
  }
  opened_ = now;
  notes_.push_back({.kind = CardDuelNoteKind::Stage,
                    .side = 0,
                    .card = -1,
                    .value = static_cast<std::int32_t>(now.second),
                    .first = -1,
                    .lost = {},
                    .board = state});
}

} // namespace dwe::app
