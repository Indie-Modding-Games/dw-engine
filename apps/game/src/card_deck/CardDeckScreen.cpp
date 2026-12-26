#include "CardDeckScreen.hpp"

#include <CoreLog.hpp>

#include "CardDeckSettings.hpp"

namespace dwe::app {

bool CardDeckScreen::open(session::DeckDesk& desk, const assets::VirtualFileSystem& files,
                          std::optional<game::card_duel::CardId> pick) {
  if (active() || !menu_.open(desk, pick)) {
    return active();
  }
  look_ = cardDuelLook(files, menu_.book().data());
  publish();
  ui_.show(CardDeckDocument, true);
  if (!ui_.isVisible(CardDeckDocument)) {
    core::logInfo("[card_deck] this UI has no deck builder");
    menu_.act("cancel");
    return false;
  }
  core::logInfo("[card_deck] opened on deck {}: {} of {} cards", menu_.page().deck + 1,
                game::card_duel::cardsIn(menu_.deck()), game::card_duel::DeckSize);
  return true;
}

void CardDeckScreen::act(std::string_view action) {
  if (!active()) {
    return;
  }
  menu_.act(action);
  publish();
  if (!active()) {
    core::logInfo("[card_deck] closed");
    ui_.hide(CardDeckDocument);
  }
}

void CardDeckScreen::type(std::string_view text, bool enter) {
  if (takesText() && (enter || !text.empty())) {
    menu_.type(text, enter);
    publish();
  }
}

void CardDeckScreen::publish() {
  screens::publish(ui_, cardDeckSettings(menu_, look_), CardDeckRevision);
}

} // namespace dwe::app
