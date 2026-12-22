#include "CardDuelScreen.hpp"

#include <CoreLog.hpp>

#include <utility>

#include "CardDuelPresenter.hpp"

namespace dwe::app {
core::Result<void> CardDuelScreen::startDuel(const game::card_duel::CardDuelData& data,
                                             const game::card_duel::MatchSetup& setup,
                                             CardDuelLook look) {
  if (auto started = table_.start(data, setup); !started) {
    return started;
  }
  look_ = std::move(look);
  finished_.reset();
  core::logInfo("[card_duel] duel opened: the player is side {}", setup.human);
  open();
  return {};
}

void CardDuelScreen::showDeck(const game::card_duel::CardDuelData& data, const CardDuelCards& deck,
                              CardDuelLook look) {
  table_.showDeck(data, deck);
  look_ = std::move(look);
  finished_.reset();
  open();
}

void CardDuelScreen::open() {
  publish();
  ui_.show(CardDuelDocument, true);
}

void CardDuelScreen::act(std::string_view action) {
  const bool duel = table_.view() == CardDuelView::Duel;
  table_.act(action);
  publish();
  if (active()) {
    return;
  }
  ui_.hide(CardDuelDocument);
  if (duel) {
    finished_ = table_.play().result();
    core::logInfo("[card_duel] duel closed: result {}", static_cast<int>(*finished_));
  }
}

std::optional<game::card_duel::MatchResult> CardDuelScreen::takeFinished() {
  return std::exchange(finished_, std::nullopt);
}

void CardDuelScreen::publish() {
  screens::publish(ui_, cardDuelSettings(table_, look_), CardDuelRevision);
}

} // namespace dwe::app
