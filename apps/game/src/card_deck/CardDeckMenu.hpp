#pragma once

#include <CardDeck.hpp>
#include <CardDeckShelf.hpp>
#include <CardDecks.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "DeckCards.hpp"

namespace dwe::app {

// Where the cursor is: the cards owned, the deck, or the filters over the cards.
enum class DeckArea : std::uint8_t { Cards, Deck, Filters };
// What is open over them: the deck's menu, the box of its name, or the question before deleting.
enum class DeckDialog : std::uint8_t { None, Menu, Name, Delete };
// The rows of the deck's menu.
enum class DeckMenuRow : std::uint8_t { Use, Complete, Rename, Copy, New, Delete };
inline constexpr std::size_t DeckMenuRows = 6;
// The filters in their order: a type each, the options and evolve cards, the level and the order.
inline constexpr std::size_t SupportFilter = game::card_duel::SpecialtyCount;
inline constexpr std::size_t LevelFilter = SupportFilter + 1;
inline constexpr std::size_t OrderFilter = LevelFilter + 1;
inline constexpr std::size_t DeckFilterCount = OrderFilter + 1;

// What the last button answered: a fault of the deck, one of the shelf, or something done.
enum class DeckNews : std::uint8_t {
  None,
  NotOwned,
  TooManyCopies,
  DeckFull,
  Unfinished,
  NoRoomForDeck,
  DeckInUse,
  Completed,
  NothingToAdd,
  NowInUse,
};
struct DeckNote {
  DeckNews news = DeckNews::None;
  game::card_duel::CardId card = 0;
  std::int32_t count = 0;
};

// The rows and columns of the cards owned, and how many show at once.
inline constexpr std::size_t CardColumns = 5;
inline constexpr std::size_t CardsShown = 2 * CardColumns;
// The names on offer for a deck, for who has no keyboard.
inline constexpr std::size_t ReadyNames = 6;

struct DeckPage {
  bool open = false;
  std::size_t deck = 0;
  DeckArea area = DeckArea::Cards;
  DeckFilters filters;
  std::size_t filter = 0;
  // The chosen card owned among the ones that pass the filters, and the first one that shows.
  std::size_t card = 0;
  std::size_t firstCard = 0;
  std::size_t stack = 0;
  DeckDialog dialog = DeckDialog::None;
  std::size_t row = 0;
  // The name as it is being typed; `row` 0 is the box and the ready names follow.
  std::string name;
  DeckNote note;

  void show(DeckDialog window) {
    dialog = window;
    row = 0;
  }
};

// The deck builder: what every button does to the decks of a desk
// (apps/docs/modules/game/card_duel.md, "The deck builder"). The screen shows its page.
class CardDeckMenu {
public:
  // False without the card pack or its rules. `pick`, if owned, is the card first chosen.
  bool open(session::DeckDesk& desk, std::optional<game::card_duel::CardId> pick = std::nullopt);
  // A button: up, confirm, remove... or a click, card:3 (docs/architecture: card_deck_action).
  void act(std::string_view action);
  [[nodiscard]] bool takesText() const { return page_.dialog == DeckDialog::Name; }
  // The keyboard's letters for the name, and Enter, which keeps it when its confirm comes. The keys
  // that confirm and also write (Space, F) only write.
  void type(std::string_view text, bool enter);

  [[nodiscard]] const DeckPage& page() const { return page_; }
  [[nodiscard]] const game::card_duel::DeckRulebook& book() const { return *book_; }
  [[nodiscard]] const game::card_duel::DeckShelf& shelf() const { return desk_->shelf(); }
  [[nodiscard]] const game::card_duel::CardCounts& deck() const {
    return shelf().decks()[page_.deck].cards;
  }
  // The cards owned that pass the filters.
  [[nodiscard]] const std::vector<game::card_duel::CardId>& cards() const { return cards_; }
  [[nodiscard]] const DeckStacks& stacks() const { return stacks_; }
  // The card under the cursor; nothing in an empty place.
  [[nodiscard]] std::optional<game::card_duel::CardId> picked() const;
  // Whether a row of the deck's menu can do anything now.
  [[nodiscard]] bool can(DeckMenuRow row) const;

private:
  friend class CardPicker;
  friend class DeckEditor;

  session::DeckDesk* desk_ = nullptr;
  std::optional<game::card_duel::DeckRulebook> book_;
  DeckPage page_;
  std::vector<game::card_duel::CardId> cards_;
  DeckStacks stacks_;
  // The confirm to come is a letter's.
  bool writing_ = false;
};

} // namespace dwe::app
