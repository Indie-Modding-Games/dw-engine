#include "CardDeckMenu.hpp"

#include <algorithm>
#include <utility>

#include "CardPicker.hpp"
#include "DeckEditor.hpp"
#include "card_duel/CardDuelCommand.hpp"

namespace dwe::app {

namespace {

namespace duel = game::card_duel;

constexpr std::string_view NamePrefix = "name:";

struct Arrow {
  int across = 0;
  int down = 0;
};

std::optional<Arrow> arrowOf(std::string_view action) {
  if (action == "left" || action == "right") {
    return Arrow{.across = arrowStep(action), .down = 0};
  }
  if (action == "up" || action == "down") {
    return Arrow{.across = 0, .down = arrowStep(action)};
  }
  return std::nullopt;
}

// Takes the last letter off a UTF-8 text.
void eraseLetter(std::string& text) {
  constexpr unsigned char ContinuationMask = 0xC0;
  constexpr unsigned char Continuation = 0x80;
  while (!text.empty() &&
         (static_cast<unsigned char>(text.back()) & ContinuationMask) == Continuation) {
    text.pop_back();
  }
  if (!text.empty()) {
    text.pop_back();
  }
}

class DeckButtons {
public:
  explicit DeckButtons(CardDeckMenu& menu) : menu_{menu}, editor_{menu}, picker_{menu} {}

  void act(std::string_view action, DeckPage& page) {
    if (page.dialog != DeckDialog::None) {
      atDialog(action, page);
      return;
    }
    if (const auto arrow = arrowOf(action)) {
      move(*arrow, page);
    } else if (action == "confirm") {
      confirm(page);
    } else if (action == "add") {
      editor_.add();
    } else if (action == "remove") {
      editor_.remove();
    } else if (action == "side") {
      page.area = page.area == DeckArea::Cards && menu_.stacks().count() > 0 ? DeckArea::Deck
                                                                             : DeckArea::Cards;
    } else if (action == "filters") {
      page.area = page.area == DeckArea::Filters ? DeckArea::Cards : DeckArea::Filters;
    } else if (action == "complete") {
      editor_.complete();
    } else if (action == "rename") {
      editor_.openName();
    } else if (action == "menu") {
      page.show(DeckDialog::Menu);
    } else if (action == "cancel") {
      editor_.close();
    } else {
      turn(action, page);
    }
  }

  // A click on what the document shows.
  void point(std::string_view verb, std::size_t slot, DeckPage& page) {
    if (page.dialog != DeckDialog::None) {
      if (verb == "row" && slot < rows(page)) {
        page.row = slot;
        confirmRow(page);
      }
      return;
    }
    if (verb == "deck") {
      editor_.showDeck(slot);
    } else if (verb == "filter" && slot < DeckFilterCount) {
      picker_.pressFilter(slot);
    } else if (verb == "card" && page.firstCard + slot < menu_.cards().size()) {
      const bool again = page.area == DeckArea::Cards && page.card == page.firstCard + slot;
      page.area = DeckArea::Cards;
      picker_.chooseCard(page.firstCard + slot);
      if (again) {
        editor_.add();
      }
    } else if (verb == "stack" && slot < menu_.stacks().count()) {
      const bool again = page.area == DeckArea::Deck && page.stack == slot;
      page.area = DeckArea::Deck;
      page.stack = slot;
      if (again) {
        editor_.remove();
      }
    } else if (verb == "pair") {
      showPair(slot);
    }
  }

private:
  // Turning the decks and the pages of cards.
  void turn(std::string_view action, DeckPage& page) {
    const std::size_t decks = menu_.shelf().decks().size();
    if (action == "deck_previous" || action == "deck_next") {
      editor_.showDeck(stepCursor(page.deck, action == "deck_next" ? 1 : -1, decks));
    } else if (action == "new") {
      editor_.newDeck();
    } else if (action == "page_next" && page.firstCard + CardsShown < menu_.cards().size()) {
      picker_.turnPage(page.firstCard + CardsShown);
    } else if (action == "page_previous" && page.firstCard > 0) {
      picker_.turnPage(page.firstCard - std::min(page.firstCard, CardsShown));
    }
  }

  void showPair(std::size_t slot) {
    if (const auto card = menu_.picked()) {
      const auto pairs = menu_.book().pairs(menu_.deck(), *card);
      if (slot < pairs.size()) {
        picker_.showCard(pairs[slot].card);
      }
    }
  }

  void move(Arrow arrow, DeckPage& page) {
    switch (page.area) {
    case DeckArea::Cards:
      moveInCards(arrow, page);
      return;
    case DeckArea::Deck:
      if (const auto stack = stackBeside(menu_.stacks(), page.stack, arrow.across, arrow.down)) {
        page.stack = *stack;
      } else if (arrow.across < 0) {
        page.area = DeckArea::Cards;
      }
      return;
    case DeckArea::Filters:
      if (arrow.across != 0) {
        page.filter = stepCursor(page.filter, arrow.across, DeckFilterCount);
      } else if (arrow.down > 0) {
        page.area = DeckArea::Cards;
      }
      return;
    }
  }

  void moveInCards(Arrow arrow, DeckPage& page) {
    const std::size_t count = menu_.cards().size();
    const std::size_t column = page.card % CardColumns;
    if (arrow.across > 0) {
      if (column + 1 < CardColumns && page.card + 1 < count) {
        picker_.chooseCard(page.card + 1);
      } else if (menu_.stacks().count() > 0) {
        page.area = DeckArea::Deck;
      }
    } else if (arrow.across < 0) {
      picker_.chooseCard(column > 0 ? page.card - 1 : page.card);
    } else if (arrow.down < 0) {
      if (page.card >= CardColumns) {
        picker_.chooseCard(page.card - CardColumns);
      } else {
        page.area = DeckArea::Filters;
      }
    } else if ((page.card / CardColumns) + 1 < (count + CardColumns - 1) / CardColumns) {
      picker_.chooseCard(page.card + CardColumns);
    }
  }

  void confirm(DeckPage& page) {
    if (page.area == DeckArea::Filters) {
      picker_.pressFilter(page.filter);
    } else {
      editor_.add();
    }
  }

  [[nodiscard]] static std::size_t rows(const DeckPage& page) {
    switch (page.dialog) {
    case DeckDialog::Menu:
      return DeckMenuRows;
    case DeckDialog::Name:
      return 1 + ReadyNames;
    case DeckDialog::Delete:
      return 2;
    case DeckDialog::None:
      break;
    }
    return 0;
  }

  void atDialog(std::string_view action, DeckPage& page) {
    if (const int step = arrowStep(action); step != 0) {
      page.row = stepCursor(page.row, step, rows(page));
    } else if (action == "confirm") {
      confirmRow(page);
    } else if (action == "cancel") {
      page.dialog = DeckDialog::None;
    } else if (action == "erase" && page.dialog == DeckDialog::Name) {
      if (page.name.empty()) {
        page.dialog = DeckDialog::None;
      }
      eraseLetter(page.name);
    } else if (action.starts_with(NamePrefix) && page.dialog == DeckDialog::Name) {
      editor_.keepName(action.substr(NamePrefix.size()));
    }
  }

  void confirmRow(DeckPage& page) {
    switch (page.dialog) {
    case DeckDialog::Menu:
      page.dialog = DeckDialog::None;
      choose(static_cast<DeckMenuRow>(page.row));
      return;
    case DeckDialog::Name:
      if (page.row == 0) {
        editor_.keepName(std::string{page.name});
      }
      return;
    case DeckDialog::Delete:
      page.dialog = DeckDialog::None;
      if (page.row == 1) {
        editor_.deleteDeck();
      }
      return;
    case DeckDialog::None:
      return;
    }
  }

  void choose(DeckMenuRow row) {
    switch (row) {
    case DeckMenuRow::Use:
      editor_.use();
      return;
    case DeckMenuRow::Complete:
      editor_.complete();
      return;
    case DeckMenuRow::Rename:
      editor_.openName();
      return;
    case DeckMenuRow::Copy:
      editor_.copyDeck();
      return;
    case DeckMenuRow::New:
      editor_.newDeck();
      return;
    case DeckMenuRow::Delete:
      editor_.askDelete();
      return;
    }
  }

  CardDeckMenu& menu_;
  DeckEditor editor_;
  CardPicker picker_;
};

} // namespace

bool CardDeckMenu::open(session::DeckDesk& desk, std::optional<duel::CardId> pick) {
  book_ = desk.rulebook();
  if (!book_ || desk.shelf().empty()) {
    return false;
  }
  desk_ = &desk;
  page_ = {};
  page_.open = true;
  page_.deck = desk.shelf().inUse();
  CardPicker picker{*this};
  picker.filter();
  DeckEditor{*this}.changed();
  if (pick) {
    picker.showCard(*pick);
  }
  return true;
}

void CardDeckMenu::act(std::string_view action) {
  if (!page_.open) {
    return;
  }
  page_.note = {};
  if (std::exchange(writing_, false) && takesText() && action == "confirm") {
    return;
  }
  DeckButtons buttons{*this};
  if (const CardDuelCommand click = parseCardDuelCommand(action);
      click.slot >= 0 && !action.starts_with(NamePrefix)) {
    buttons.point(click.verb, static_cast<std::size_t>(click.slot), page_);
    return;
  }
  buttons.act(action, page_);
}

void CardDeckMenu::type(std::string_view text, bool enter) {
  if (!takesText()) {
    return;
  }
  constexpr std::string_view Spaces = " ";
  if (page_.row > 0) {
    // On a ready name Space and Enter are the confirm button's.
    if (text.find_first_not_of(Spaces) == std::string_view::npos) {
      return;
    }
    page_.row = 0;
  }
  page_.name += text;
  page_.name.resize(duel::firstLetters(page_.name, book_->rules().nameLength).size());
  writing_ = !enter;
}

std::optional<duel::CardId> CardDeckMenu::picked() const {
  if (page_.area == DeckArea::Deck) {
    return page_.stack < stacks_.count() ? std::optional{stacks_.at(page_.stack)} : std::nullopt;
  }
  return page_.card < cards_.size() ? std::optional{cards_[page_.card]} : std::nullopt;
}

bool CardDeckMenu::can(DeckMenuRow row) const {
  switch (row) {
  case DeckMenuRow::Use:
    return page_.deck != shelf().inUse() && book_->check(deck()).ok();
  case DeckMenuRow::Complete:
    return duel::cardsIn(deck()) < static_cast<std::int32_t>(duel::DeckSize);
  case DeckMenuRow::Rename:
    return true;
  case DeckMenuRow::Copy:
  case DeckMenuRow::New:
    return shelf().decks().size() < book_->rules().decks;
  case DeckMenuRow::Delete:
    return page_.deck != shelf().inUse();
  }
  return false;
}

} // namespace dwe::app
