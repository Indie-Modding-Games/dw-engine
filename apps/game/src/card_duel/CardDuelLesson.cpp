#include "CardDuelLesson.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <utility>

#include "CardDuelCommand.hpp"

namespace dwe::app {
namespace {

namespace duel = game::card_duel;
using duel::LessonAct;

constexpr std::array<std::string_view, duel::AttackCount> AttackActions{"attack:0", "attack:1",
                                                                        "attack:2"};

bool readsOn(std::string_view action) {
  return action == "confirm" || action == "next";
}

bool allows(const CardDuelCardPlan& card, LessonAct act) {
  switch (act) {
  case LessonAct::Place:
    return card.use == CardDuelUse::Place;
  case LessonAct::Charge:
    return !card.charge.empty();
  case LessonAct::Evolve:
    return card.use == CardDuelUse::Evolve;
  case LessonAct::Support:
    return card.use == CardDuelUse::Support;
  case LessonAct::Read:
  case LessonAct::Attack:
    break;
  }
  return false;
}

// The slot of the hand whose card can make the move now.
std::optional<std::int8_t> slotFor(const CardDuelPlay& play, const duel::LessonStep& step) {
  const duel::PlayerState& player = play.match()->state().player(play.match()->human());
  const auto hand = player.zones.hand.slots();
  for (std::size_t slot = 0; slot < hand.size(); ++slot) {
    if (hand[slot] != duel::NoCard && player.card(hand[slot]).id == step.card &&
        allows(play.choices().plan().hand.at(slot), step.act)) {
      return static_cast<std::int8_t>(slot);
    }
  }
  return std::nullopt;
}

// The first click on a card only takes the cursor there.
void pointAt(CardDuelPlay& play, std::int8_t slot) {
  if (play.choices().spot() != CardDuelSpot{.kind = CardDuelSpotKind::Hand, .slot = slot}) {
    play.act(std::format("card:{}", slot));
  }
}

} // namespace

CardDuelLesson::CardDuelLesson(duel::CardLesson script) : script_{std::move(script)} {
  ending_.line = script_.ending;
}

const duel::LessonStep* CardDuelLesson::told() const {
  if (!telling_) {
    return nullptr;
  }
  return over_ ? &ending_ : &script_.steps[at_];
}

void CardDuelLesson::follow(CardDuelPlay& play) {
  telling_ = false;
  slot_.reset();
  if (play.match() == nullptr || play.pages().first() != nullptr) {
    return;
  }
  if (play.result() != duel::MatchResult::Playing) {
    telling_ = !std::exchange(over_, true);
    return;
  }
  const auto turn = play.match()->state().turn;
  while (at_ < script_.steps.size() && script_.steps[at_].turn < turn) {
    ++at_;
  }
  if (!play.choosing() || at_ == script_.steps.size() || script_.steps[at_].turn != turn) {
    return;
  }
  const duel::LessonStep& step = script_.steps[at_];
  if (step.act == LessonAct::Read) {
    telling_ = true;
  } else if (step.act == LessonAct::Attack) {
    telling_ = std::ranges::contains(play.choices().spots(), CardDuelSpotKind::Attack,
                                     &CardDuelSpot::kind);
  } else if ((slot_ = slotFor(play, step))) {
    pointAt(play, *slot_);
    telling_ = true;
  }
}

std::string_view CardDuelLesson::take(std::string_view action) {
  if (action == "cancel" && !over_) {
    return action;
  }
  if (told()->act != LessonAct::Read) {
    return takeMove(action);
  }
  if (readsOn(action) || action == "cancel") {
    at_ += over_ ? 0 : 1;
  }
  return {};
}

std::string_view CardDuelLesson::takeMove(std::string_view action) {
  const duel::LessonStep& step = script_.steps[at_];
  const CardDuelCommand command = parseCardDuelCommand(action);
  const bool clicked = command.verb == "card" && slot_ && command.slot == *slot_;
  std::string_view move;
  if (step.act == LessonAct::Attack) {
    const std::string_view wanted = AttackActions.at(step.attack);
    move = readsOn(action) || action == wanted ? wanted : "";
  } else if (step.act == LessonAct::Charge) {
    move = clicked || action == "charge" ? "charge" : "";
  } else {
    move = clicked || action == "confirm" ? "confirm" : "";
  }
  at_ += move.empty() ? 0 : 1;
  return move;
}

} // namespace dwe::app
