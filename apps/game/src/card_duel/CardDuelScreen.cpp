#include "CardDuelScreen.hpp"

#include <CoreLog.hpp>

#include <utility>

#include "CardDuelPresenter.hpp"
#include "core/settings/UserConfig.hpp"

namespace dwe::app {
core::Result<void> CardDuelScreen::startDuel(const game::card_duel::CardDuelData& data,
                                             const game::card_duel::MatchSetup& setup,
                                             CardDuelLook look,
                                             const game::card_duel::CardLesson* lesson) {
  if (auto started = table_.start(data, setup, lesson); !started) {
    return started;
  }
  shown_.look = std::move(look);
  finished_.reset();
  ++shown_.duels;
  if (lesson != nullptr) {
    guideShown();
  }
  shown_.acting.open(shown_.look, config_);
  core::logInfo("[card_duel] duel opened: the player is side {}", setup.human);
  open();
  return {};
}

void CardDuelScreen::showDeck(const game::card_duel::CardDuelData& data, const CardDuelCards& deck,
                              CardDuelLook look) {
  table_.showDeck(data, deck);
  shown_.look = std::move(look);
  finished_.reset();
  open();
}

void CardDuelScreen::showGuide(const game::card_duel::CardDuelData& data, CardDuelLook look) {
  table_.showGuide(data);
  guideShown();
  shown_.look = std::move(look);
  finished_.reset();
  open();
}

void CardDuelScreen::keepIn(UserConfig* config, CardDuelActors* actors) {
  config_ = config;
  shown_.acting = CardDuelActing{actors};
}

bool CardDuelScreen::guideDue() const {
  return config_ != nullptr && config_->file &&
         !config_->settings.ui.cardGuideShown.value_or(false);
}

void CardDuelScreen::offerGuide() {
  if (shown_.look.guide.empty() || table_.view() != CardDuelView::Duel) {
    return;
  }
  table_.guideReady(guideDue());
  if (table_.over().guide) {
    guideShown();
  }
}

void CardDuelScreen::guideShown() {
  if (guideDue()) {
    config_->settings.ui.cardGuideShown = true;
    config_->save();
  }
}

void CardDuelScreen::open() {
  publish();
  ui_.show(CardDuelDocument, true);
}

void CardDuelScreen::act(std::string_view action) {
  if (shown_.acting.act(action, shown_.look)) {
    return;
  }
  const bool duel = table_.view() == CardDuelView::Duel;
  if (action == GuideReadyAction) {
    offerGuide();
  } else {
    table_.act(action);
  }
  publish();
  if (active()) {
    return;
  }
  ui_.hide(CardDuelDocument);
  shown_.acting.close(shown_.look);
  if (duel) {
    finished_ = table_.play().result();
    core::logInfo("[card_duel] duel closed: result {}", static_cast<int>(*finished_));
  }
}

std::optional<game::card_duel::MatchResult> CardDuelScreen::takeFinished() {
  return std::exchange(finished_, std::nullopt);
}

void CardDuelScreen::publish() {
  screens::publish(ui_, cardDuelSettings(table_, shown_.look), CardDuelRevision);
}

} // namespace dwe::app
