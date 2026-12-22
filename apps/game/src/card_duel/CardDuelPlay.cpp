#include "CardDuelPlay.hpp"

#include <CoreLog.hpp>

#include <algorithm>
#include <utility>

namespace dwe::app {
namespace {

namespace duel = game::card_duel;

bool isOnward(std::string_view verb) {
  return verb == "confirm" || verb == "cancel" || verb == "next";
}

} // namespace

core::Result<void> CardDuelPlay::start(const duel::CardDuelData& data,
                                       const duel::MatchSetup& setup) {
  auto match = duel::Match::start(data, setup);
  if (!match) {
    return std::unexpected{match.error()};
  }
  match_.emplace(std::move(*match));
  question_ = {};
  const auto opening = match_->opening();
  pages_ = {};
  pages_.add(opening.front().after, opening, match_->human());
  pages_.openStage(match_->state());
  choices_ = {match_->duel(), match_->human()};
  return {};
}

duel::MatchResult CardDuelPlay::result() const {
  return match_ ? match_->result() : duel::MatchResult::Playing;
}

const duel::DuelState* CardDuelPlay::board() const {
  if (const CardDuelNote* page = pages_.first()) {
    return &page->board;
  }
  return match_ ? &match_->state() : nullptr;
}

bool CardDuelPlay::choosing() const {
  return match_ && pages_.first() == nullptr && question_.asked == CardDuelAsk::None &&
         result() == duel::MatchResult::Playing;
}

bool CardDuelPlay::canGoBack() const {
  return choosing() && match_->state().phase == duel::Phase::EvolveTarget;
}

bool CardDuelPlay::act(std::string_view action) {
  if (!match_) {
    return true;
  }
  if (question_.asked != CardDuelAsk::None) {
    const auto agreed = question_.answer(action);
    return agreed && settle(*agreed);
  }
  const CardDuelCommand command = parseCardDuelCommand(action);
  if (pages_.first() != nullptr) {
    if (isOnward(command.verb)) {
      pages_.turn();
    }
    return false;
  }
  if (result() != duel::MatchResult::Playing) {
    return isOnward(command.verb);
  }
  choose(command);
  return false;
}

bool CardDuelPlay::settle(CardDuelAsk agreed) {
  switch (agreed) {
  case CardDuelAsk::Leave:
    match_->concede();
    core::logInfo("[card_duel] the player left the duel");
    return true;
  case CardDuelAsk::EndStage:
    play(choices_.plan().pass);
    break;
  case CardDuelAsk::Redraw:
    play(choices_.plan().redraw);
    break;
  case CardDuelAsk::None:
    break;
  }
  return false;
}

void CardDuelPlay::choose(const CardDuelCommand& command) {
  if (const int step = arrowStep(command.verb); step != 0) {
    choices_.step(step);
  } else if (command.verb == "confirm") {
    confirm();
  } else if (command.verb == "next") {
    next();
  } else if (command.verb == "attack") {
    attack(command.slot);
  } else if (command.verb == "deck") {
    if (choices_.moveTo({.kind = CardDuelSpotKind::Deck})) {
      confirm();
    }
  } else if (command.verb == "card") {
    const auto before = choices_.spot();
    choices_.moveTo(
        {.kind = CardDuelSpotKind::Hand, .slot = static_cast<std::int8_t>(command.slot)});
    if (choices_.cardPlan() != nullptr && choices_.spot() == before) {
      play(choices_.cardPlan()->play);
    }
  } else if (command.verb == "charge" && choices_.cardPlan() != nullptr) {
    play(choices_.cardPlan()->charge);
  } else if (command.verb == "redraw" && !choices_.plan().redraw.empty()) {
    question_.ask(CardDuelAsk::Redraw);
  } else if (command.verb == "leave") {
    question_.ask(CardDuelAsk::Leave);
  } else if (command.verb == "cancel" && canGoBack()) {
    play({{.kind = duel::MoveKind::CancelEvolveCard, .player = match_->human()}});
  }
}

// What the spot under the cursor does; a card with nothing to do now goes on like the button.
void CardDuelPlay::confirm() {
  const auto at = choices_.spot();
  const CardDuelCardPlan* card = choices_.cardPlan();
  if (at && at->kind == CardDuelSpotKind::Deck) {
    play({{.kind = duel::MoveKind::SupportFromDeck, .player = match_->human()}});
  } else if (card != nullptr && !card->play.empty()) {
    play(card->play);
  } else {
    next();
  }
}

void CardDuelPlay::attack(int slot) {
  const CardDuelSpot wanted{.kind = CardDuelSpotKind::Attack,
                            .slot = static_cast<std::int8_t>(slot)};
  if (std::ranges::contains(choices_.spots(), wanted)) {
    play({{.kind = duel::MoveKind::Attack, .player = match_->human(), .index = wanted.slot}});
  }
}

void CardDuelPlay::next() {
  const auto at = choices_.spot();
  if (at && at->kind == CardDuelSpotKind::Attack) {
    attack(at->slot);
  } else if (choices_.plan().pass.empty()) {
    return;
  } else if (choices_.plan().somethingLeft()) {
    question_.ask(CardDuelAsk::EndStage);
  } else {
    play(choices_.plan().pass);
  }
}

void CardDuelPlay::play(std::vector<duel::Move> moves) {
  if (moves.empty()) {
    return;
  }
  for (const duel::Move& move : moves) {
    const duel::DuelState before = match_->state();
    auto beats = match_->play(move);
    if (!beats) {
      core::logWarning("[card_duel] {}", beats.error().message);
      break;
    }
    pages_.add(before, *beats, match_->human());
  }
  pages_.openStage(match_->state());
  choices_ = {match_->duel(), match_->human()};
}

} // namespace dwe::app
