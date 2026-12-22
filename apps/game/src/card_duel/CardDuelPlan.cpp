#include "CardDuelPlan.hpp"

#include <algorithm>
#include <optional>
#include <ranges>

namespace dwe::app {
namespace {

namespace duel = game::card_duel;
using duel::MoveKind;

bool isPass(MoveKind kind) {
  return kind == MoveKind::KeepHand || kind == MoveKind::Skip;
}

CardDuelUse useOf(MoveKind kind) {
  switch (kind) {
  case MoveKind::Place:
    return CardDuelUse::Place;
  case MoveKind::PlayEvolveCard:
    return CardDuelUse::EvolveCard;
  case MoveKind::Evolve:
    return CardDuelUse::Evolve;
  case MoveKind::Support:
    return CardDuelUse::Support;
  default:
    return CardDuelUse::None;
  }
}

std::vector<duel::Move> withMove(std::vector<duel::Move> moves, const duel::Move& last) {
  moves.push_back(last);
  return moves;
}

bool evolveCardWorks(duel::Duel duel, const duel::Move& move) {
  const auto events = duel.apply(move);
  return events &&
         (duel.state().phase == duel::Phase::EvolveTarget ||
          std::ranges::contains(*events, duel::EventKind::Devolved, &duel::DuelEvent::kind));
}

std::size_t slotOf(const duel::DuelState& state, std::uint8_t player, duel::CardRef card) {
  const auto slots = state.player(player).zones.hand.slots();
  return static_cast<std::size_t>(std::ranges::find(slots, card) - slots.begin());
}

// Walks the player's steps from the duel as it is, always passing, up to the attack.
class Planner {
public:
  Planner(const duel::Duel& duel, std::uint8_t human)
      : duel_{duel}, start_{duel.state()}, human_{human}, stage_{stageOf(start_.phase)} {}

  CardDuelPlan run() {
    while (duel_.pending().player == human_ && !duel_.over()) {
      const duel::Phase phase = duel_.state().phase;
      const bool here = stageOf(phase) == stage_;
      if (!here) {
        leave(phase);
      }
      const auto pass = readMoves(here);
      if (!pass) {
        break;
      }
      if (here) {
        passed_.push_back(*pass);
      }
      if (stage_ == CardDuelStage::Battle || !duel_.apply(*pass)) {
        break;
      }
    }
    finish();
    return std::move(plan_);
  }

private:
  std::optional<duel::Move> readMoves(bool here) {
    std::optional<duel::Move> pass;
    for (const duel::Move& move : duel_.legalMoves()) {
      if (isPass(move.kind)) {
        pass = move;
      } else if (move.kind == MoveKind::Evolve) {
        plan_.hand.at(slotOf(start_, human_, move.index)).evolvable = true;
      }
      if (here) {
        read(move);
      }
    }
    return pass;
  }

  void read(const duel::Move& move) {
    if (move.kind == MoveKind::Redraw) {
      plan_.redraw = withMove(passed_, move);
      return;
    }
    if (move.kind == MoveKind::SupportFromDeck) {
      plan_.fromDeck = true;
      return;
    }
    if (move.kind == MoveKind::Attack || move.index == duel::NoCard) {
      return;
    }
    CardDuelCardPlan& card = plan_.hand.at(slotOf(start_, human_, move.index));
    if (move.kind == MoveKind::ChargePoints) {
      card.charge = withMove(passed_, move);
      return;
    }
    card.use = useOf(move.kind);
    card.play = withMove(passed_, move);
    card.useful = move.kind != MoveKind::PlayEvolveCard || evolveCardWorks(duel_, move);
    if (move.kind == MoveKind::Place) {
      const auto level = start_.player(human_).card(move.index).creature.level;
      card.divisor = 1 << std::max(static_cast<int>(level) - 1, 0);
    }
  }

  void leave(duel::Phase next) {
    if (plan_.goal == CardDuelGoal::None) {
      plan_.goal =
          stageOf(next) == CardDuelStage::Evolve ? CardDuelGoal::Evolve : CardDuelGoal::Battle;
    }
  }

  void finish() {
    plan_.pass = passed_;
    if (start_.phase == duel::Phase::Attack) {
      plan_.goal = CardDuelGoal::Support;
    } else if (stage_ == CardDuelStage::Battle) {
      plan_.goal = CardDuelGoal::Strike;
    } else if (plan_.goal == CardDuelGoal::None && !passed_.empty()) {
      plan_.goal = CardDuelGoal::Battle;
    }
    if (duel_.state().phase == duel::Phase::Place) {
      plan_.pass.clear();
      plan_.goal = CardDuelGoal::None;
    }
  }

  duel::Duel duel_;
  duel::DuelState start_;
  std::uint8_t human_;
  CardDuelStage stage_;
  std::vector<duel::Move> passed_;
  CardDuelPlan plan_;
};

} // namespace

bool CardDuelPlan::canCharge() const {
  return std::ranges::any_of(hand, [](const auto& card) { return !card.charge.empty(); });
}

bool CardDuelPlan::somethingLeft() const {
  return canCharge() || fromDeck ||
         std::ranges::any_of(hand, [](const auto& card) { return card.useful; });
}

CardDuelPlan planCardDuel(const duel::Duel& duel, std::uint8_t human) {
  if (duel.over()) {
    return {};
  }
  return Planner{duel, human}.run();
}

} // namespace dwe::app
