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

int deckStep(std::string_view action) {
  const int step = arrowStep(action);
  return action == "up" || action == "down" ? step * DeckColumns : step;
}

} // namespace

core::Result<void> CardDuelTable::start(const duel::CardDuelData& data,
                                        const duel::MatchSetup& setup) {
  if (auto started = play_.start(data, setup); !started) {
    return started;
  }
  close();
  data_ = &data;
  view_ = CardDuelView::Duel;
  return {};
}

void CardDuelTable::showDeck(const duel::CardDuelData& data, const CardDuelCards& deck) {
  close();
  data_ = &data;
  play_ = {};
  deck_ = {.cards = deck, .cursor = 0};
  view_ = CardDuelView::Deck;
}

void CardDuelTable::close() {
  view_ = CardDuelView::Closed;
  panel_ = {};
  menu_ = {};
}

void CardDuelTable::act(std::string_view action) {
  if (panel_.isOpen()) {
    panel_.act(action);
    if (view_ == CardDuelView::Deck) {
      deck_.cursor = panel_.index();
    }
  } else if (view_ == CardDuelView::Deck) {
    actInDeck(action);
  } else if (view_ == CardDuelView::Duel) {
    actInDuel(action);
  }
}

bool CardDuelTable::tableHasKeys() const {
  return view_ == CardDuelView::Duel && !panel_.isOpen() && !menu_.open &&
         play_.question().asked == CardDuelAsk::None;
}

void CardDuelTable::actInDuel(std::string_view action) {
  if (menu_.open) {
    const auto entry = menu_.act(action);
    if (entry == CardDuelMenuEntry::Cards) {
      lookAtCursor(panel_, play_);
    } else if (entry == CardDuelMenuEntry::Leave) {
      play_.act("leave");
    }
    return;
  }
  const bool choosing = play_.choosing();
  if (choosing && isPanelKey(action)) {
    lookAtCursor(panel_, play_);
  } else if (choosing && action.starts_with(LookAction)) {
    lookAt(panel_, play_, action.substr(LookAction.size()));
  } else if (choosing && action == "cancel" && !play_.canGoBack()) {
    menu_ = {.open = true, .cursor = 0};
  } else if (play_.act(action)) {
    close();
  }
}

void CardDuelTable::actInDeck(std::string_view action) {
  const CardDuelCommand command = parseCardDuelCommand(action);
  const bool clicked = command.verb == "card" && command.slot >= 0 &&
                       command.slot < static_cast<int>(deck_.cards.size());
  if (action == "cancel") {
    close();
    return;
  }
  deck_.cursor = clicked ? static_cast<std::size_t>(command.slot)
                         : stepCursor(deck_.cursor, deckStep(action), deck_.cards.size());
  if (clicked || action == "confirm" || isPanelKey(action)) {
    panel_.open({deck_.cards.begin(), deck_.cards.end()}, deck_.cursor);
  }
}

} // namespace dwe::app
