#include "CardDuelTable.hpp"

#include <algorithm>
#include <iterator>
#include <utility>
#include <vector>

#include "CardDuelSight.hpp"

namespace dwe::app {
namespace {

namespace duel = game::card_duel;

// The deck view's grid: ten cards a row.
constexpr int DeckColumns = 10;
constexpr std::string_view LookAction = "look:";

bool isPanelKey(std::string_view action) {
  return action == "view" || action == "menu";
}

void openPanel(CardDuelPanel& panel, const std::vector<CardDuelSeen>& seen, std::size_t index) {
  std::vector<std::int32_t> cards;
  std::ranges::transform(seen, std::back_inserter(cards), &CardDuelSeen::card);
  panel.open(std::move(cards), index);
}

// The panel on the card under the cursor, else on the player's creature.
void lookAtCursor(CardDuelPanel& panel, const CardDuelPlay& play) {
  const auto seen = cardsInView(play);
  const auto at = play.choices().spot();
  const auto pointed = std::ranges::find_if(seen, [&](const CardDuelSeen& card) {
    return at && at->kind == CardDuelSpotKind::Hand && card.zone == CardDuelZone::Hand &&
           card.slot == at->slot;
  });
  const auto creature = findInView(seen, cardDuelZoneName(CardDuelZone::Active), 0);
  openPanel(panel, seen,
            pointed != seen.end() ? static_cast<std::size_t>(pointed - seen.begin())
                                  : creature.value_or(0));
}

// The panel on the first card of a zone, "discard:1"; an empty zone opens nothing.
void lookAt(CardDuelPanel& panel, const CardDuelPlay& play, std::string_view place) {
  const CardDuelCommand look = parseCardDuelCommand(place);
  const auto seen = cardsInView(play);
  if (const auto found = findInView(seen, look.verb, look.slot)) {
    openPanel(panel, seen, *found);
  }
}

// An action on the free table; true once the duel is to close.
bool actOnTable(CardDuelPlay& play, CardDuelCovers& over, std::string_view action) {
  const bool choosing = play.choosing();
  if (choosing && isPanelKey(action)) {
    lookAtCursor(over.panel, play);
  } else if (choosing && action.starts_with(LookAction)) {
    lookAt(over.panel, play, action.substr(LookAction.size()));
  } else if (choosing && action == "cancel" && !play.canGoBack()) {
    over.menu = {.open = true, .cursor = 0, .guide = over.guideKnown};
  } else {
    return play.act(action);
  }
  return false;
}

int deckStep(std::string_view action) {
  const int step = arrowStep(action);
  return action == "up" || action == "down" ? step * DeckColumns : step;
}

// An action over the deck shown card by card; true once it is to close.
bool actInDeck(CardDuelDeck& deck, CardDuelPanel& panel, std::string_view action) {
  if (action == "cancel") {
    return true;
  }
  const CardDuelCommand command = parseCardDuelCommand(action);
  const bool clicked = command.verb == "card" && command.slot >= 0 &&
                       command.slot < static_cast<int>(deck.cards.size());
  deck.cursor = clicked ? static_cast<std::size_t>(command.slot)
                        : stepCursor(deck.cursor, deckStep(action), deck.cards.size());
  if (clicked || action == "confirm" || isPanelKey(action)) {
    panel.open({deck.cards.begin(), deck.cards.end()}, deck.cursor);
  }
  return false;
}

} // namespace

core::Result<void> CardDuelTable::start(const duel::CardDuelData& data,
                                        const duel::MatchSetup& setup,
                                        const duel::CardLesson* lesson) {
  if (auto started = play_.start(data, setup); !started) {
    return started;
  }
  close();
  data_ = &data;
  view_ = CardDuelView::Duel;
  if (lesson != nullptr) {
    lesson_.emplace(*lesson).follow(play_);
  }
  return {};
}

void CardDuelTable::showDeck(const duel::CardDuelData& data, const CardDuelCards& deck) {
  close();
  data_ = &data;
  play_ = {};
  deck_ = {.cards = deck, .cursor = 0};
  view_ = CardDuelView::Deck;
}

void CardDuelTable::showGuide(const duel::CardDuelData& data) {
  close();
  data_ = &data;
  play_ = {};
  view_ = CardDuelView::Guide;
}

void CardDuelTable::guideReady(bool first) {
  over_.guideKnown = true;
  over_.guide = over_.guide || (first && view_ == CardDuelView::Duel);
}

void CardDuelTable::close() {
  view_ = CardDuelView::Closed;
  over_ = {};
  lesson_.reset();
}

void CardDuelTable::act(std::string_view action) {
  if (over_.panel.isOpen()) {
    over_.panel.act(action);
    if (view_ == CardDuelView::Deck) {
      deck_.cursor = over_.panel.index();
    }
  } else if (view_ == CardDuelView::Deck) {
    if (actInDeck(deck_, over_.panel, action)) {
      close();
    }
  } else if (view_ == CardDuelView::Guide) {
    close();
  } else if (view_ == CardDuelView::Duel) {
    actInDuel(action);
  }
}

bool CardDuelTable::tableHasKeys() const {
  return view_ == CardDuelView::Duel && !over_.panel.isOpen() && !over_.menu.open && !over_.guide &&
         play_.question().asked == CardDuelAsk::None;
}

void CardDuelTable::actInDuel(std::string_view action) {
  if (over_.guide) {
    over_.guide = false;
    return;
  }
  if (over_.menu.open) {
    const auto entry = over_.menu.act(action);
    if (entry == CardDuelMenuEntry::Cards) {
      lookAtCursor(over_.panel, play_);
    } else if (entry == CardDuelMenuEntry::Leave) {
      play_.act("leave");
    } else if (entry == CardDuelMenuEntry::Guide) {
      over_.guide = true;
    }
    return;
  }
  const bool told = lesson_ && lesson_->told() != nullptr && tableHasKeys();
  if (const std::string_view move = told ? lesson_->take(action) : action;
      !move.empty() && actOnTable(play_, over_, move)) {
    close();
  }
  if (lesson_) {
    lesson_->follow(play_);
  }
}

} // namespace dwe::app
