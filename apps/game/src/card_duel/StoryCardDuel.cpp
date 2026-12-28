#include "StoryCardDuel.hpp"

#include <CoreLog.hpp>

#include <chrono>
#include <utility>

#include "CardDuelScreen.hpp"
#include "card_deck/CardDeckScreen.hpp"

namespace dwe::app {
namespace {

using session::CardDuelAnswer;
using session::CardDuelMode;

} // namespace

bool StoryCardDuel::take(const session::StoryScreenRequest& request) {
  if (request.screen != session::StoryScreen::CardDuel) {
    return false;
  }
  waiting_ = request.waits;
  const auto asked = request.first;
  mode_ = asked >= 0 && asked <= static_cast<std::int64_t>(CardDuelMode::ShowDeck)
              ? static_cast<CardDuelMode>(asked)
              : CardDuelMode::Practice;
  open_ = open(mode_);
  if (!open_ && desc_.adapter != nullptr) {
    if (auto written = desc_.adapter->answer(CardDuelAnswer::NoPack); !written) {
      core::logWarning("[card_duel] {}", written.error().message);
    }
  }
  return true;
}

bool StoryCardDuel::open(CardDuelMode mode) {
  if (desc_.screen == nullptr || desc_.adapter == nullptr || desc_.adapter->data() == nullptr) {
    return false;
  }
  const game::card_duel::CardDuelData& data = *desc_.adapter->data();
  if (mode == CardDuelMode::ShowDeck) {
    return openDecks(data);
  }
  const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
  auto setup = desc_.adapter->setupFor(mode, static_cast<std::uint64_t>(now) ^ ++duels_);
  if (!setup) {
    core::logWarning("[card_duel] {}", setup.error().message);
    return false;
  }
  CardDuelLook look =
      desc_.files != nullptr ? cardDuelLook(*desc_.files, data, *setup) : CardDuelLook{};
  if (const game::card_duel::CardDuelRules* rules = desc_.adapter->rules()) {
    look.guide = rules->guide;
  }
  if (auto started = desc_.screen->startDuel(data, *setup, std::move(look)); !started) {
    core::logWarning("[card_duel] {}", started.error().message);
    return false;
  }
  return true;
}

// A UI with no builder shows the deck the duels play.
bool StoryCardDuel::openDecks(const game::card_duel::CardDuelData& data) {
  if (desc_.builder != nullptr && desc_.decks != nullptr && desc_.files != nullptr &&
      desc_.builder->open(*desc_.decks, *desc_.files)) {
    return true;
  }
  auto deck = desc_.adapter->playerDeck();
  if (!deck) {
    core::logWarning("[card_duel] {}", deck.error().message);
    return false;
  }
  desc_.screen->showDeck(
      data, *deck, desc_.files != nullptr ? cardDuelLook(*desc_.files, data) : CardDuelLook{});
  return true;
}

bool StoryCardDuel::active() const {
  return open_ && ((desc_.screen != nullptr && desc_.screen->active()) ||
                   (desc_.builder != nullptr && desc_.builder->active()));
}

void StoryCardDuel::act(std::string_view action) {
  if (active() && desc_.screen->active()) {
    desc_.screen->act(action);
  }
}

void StoryCardDuel::update(session::StoryScenes& scenes) {
  if (active()) {
    return;
  }
  if (std::exchange(open_, false)) {
    finish();
  }
  if (std::exchange(waiting_, false)) {
    scenes.screenClosed();
  }
}

void StoryCardDuel::finish() {
  const auto result = desc_.screen->takeFinished();
  if (mode_ == CardDuelMode::ShowDeck) {
    if (auto written = desc_.adapter->answer(CardDuelAnswer::DeckShown); !written) {
      core::logWarning("[card_duel] {}", written.error().message);
    }
    return;
  }
  auto reward =
      desc_.adapter->finish(mode_, result.value_or(game::card_duel::MatchResult::Playing));
  if (!reward) {
    core::logWarning("[card_duel] {}", reward.error().message);
  }
}

} // namespace dwe::app
