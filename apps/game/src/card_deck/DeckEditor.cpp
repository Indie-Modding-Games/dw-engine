#include "DeckEditor.hpp"

#include <algorithm>
#include <cstdint>

namespace dwe::app {

namespace duel = game::card_duel;

namespace {

DeckNews newsOf(duel::DeckFault fault) {
  switch (fault) {
  case duel::DeckFault::NotOwned:
    return DeckNews::NotOwned;
  case duel::DeckFault::TooManyCopies:
    return DeckNews::TooManyCopies;
  case duel::DeckFault::TooMany:
    return DeckNews::DeckFull;
  case duel::DeckFault::None:
  case duel::DeckFault::TooFew:
  case duel::DeckFault::NoCreature:
    return DeckNews::None;
  }
  return DeckNews::None;
}

} // namespace

void DeckEditor::changed() {
  menu_.stacks_ = deckStacks(menu_.book_->data(), menu_.deck());
  page_.stack = std::min(page_.stack, std::max<std::size_t>(menu_.stacks_.count(), 1) - 1);
  menu_.desk_->keep();
}

void DeckEditor::showDeck(std::size_t deck) {
  if (deck < menu_.shelf().decks().size()) {
    page_.deck = deck;
    page_.stack = 0;
    changed();
    if (page_.area == DeckArea::Deck && menu_.stacks_.count() == 0) {
      page_.area = DeckArea::Cards;
    }
  }
}

void DeckEditor::add() {
  const auto card = menu_.picked();
  if (!card) {
    return;
  }
  const duel::DeckCheck answer = menu_.book_->checkAdd(menu_.deck(), *card);
  if (!answer.ok()) {
    const bool allIn = answer.fault == duel::DeckFault::NotOwned;
    page_.note = {.news = newsOf(answer.fault),
                  .card = answer.card,
                  .count = allIn ? menu_.book_->usable(*card) : answer.count};
    return;
  }
  ++cards()[*card];
  changed();
  follow(*card);
}

void DeckEditor::remove() {
  const auto card = menu_.picked();
  if (!card || duel::copiesIn(menu_.deck(), *card) == 0) {
    return;
  }
  if (--cards()[*card] == 0) {
    cards().erase(*card);
  }
  changed();
  follow(*card);
  if (menu_.stacks_.count() == 0) {
    page_.area = DeckArea::Cards;
  }
}

void DeckEditor::complete() {
  const std::int32_t before = duel::cardsIn(menu_.deck());
  cards() = menu_.book_->complete(menu_.deck());
  const std::int32_t added = duel::cardsIn(menu_.deck()) - before;
  page_.note = {.news = added > 0 ? DeckNews::Completed : DeckNews::NothingToAdd, .count = added};
  changed();
}

void DeckEditor::use() {
  if (!menu_.book_->check(menu_.deck()).ok()) {
    page_.note = {.news = DeckNews::Unfinished};
    return;
  }
  shelf().use(page_.deck);
  menu_.desk_->keep();
  page_.note = {.news = DeckNews::NowInUse};
}

void DeckEditor::addDeck(std::optional<std::size_t> made) {
  if (!made) {
    page_.note = {.news = DeckNews::NoRoomForDeck,
                  .count = static_cast<std::int32_t>(menu_.book_->rules().decks)};
    return;
  }
  showDeck(*made);
}

void DeckEditor::newDeck() {
  addDeck(shelf().add({}, menu_.book_->rules()));
}

void DeckEditor::copyDeck() {
  addDeck(shelf().copy(page_.deck, menu_.book_->rules()));
}

void DeckEditor::askDelete() {
  if (page_.deck == menu_.shelf().inUse()) {
    page_.note = {.news = DeckNews::DeckInUse};
    return;
  }
  page_.show(DeckDialog::Delete);
}

void DeckEditor::deleteDeck() {
  if (shelf().remove(page_.deck) == duel::ShelfFault::None) {
    showDeck(std::min(page_.deck, menu_.shelf().decks().size() - 1));
  }
}

void DeckEditor::openName() {
  page_.show(DeckDialog::Name);
  page_.name = menu_.shelf().decks()[page_.deck].name;
}

void DeckEditor::keepName(std::string_view name) {
  shelf().rename(page_.deck, name, menu_.book_->rules());
  menu_.desk_->keep();
  page_.dialog = DeckDialog::None;
}

void DeckEditor::close() {
  menu_.desk_->keep();
  page_ = {};
}

duel::DeckShelf& DeckEditor::shelf() {
  return menu_.desk_->shelf();
}

duel::CardCounts& DeckEditor::cards() {
  return *shelf().cards(page_.deck);
}

void DeckEditor::follow(duel::CardId card) {
  for (std::size_t stack = 0; stack < menu_.stacks_.count(); ++stack) {
    if (menu_.stacks_.at(stack) == card) {
      page_.stack = stack;
    }
  }
}

} // namespace dwe::app
