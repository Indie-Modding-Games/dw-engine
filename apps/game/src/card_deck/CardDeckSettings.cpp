#include "CardDeckSettings.hpp"

#include <array>
#include <cstddef>
#include <format>
#include <string>

#include "CardDeckMenu.hpp"
#include "card_duel/CardDuelBoardSettings.hpp"

namespace dwe::app {
namespace {

namespace duel = game::card_duel;
using screens::ScreenSettings;

constexpr std::array<std::string_view, 3> AreaNames{"cards", "deck", "filters"};
constexpr std::array<std::string_view, 4> DialogNames{"none", "menu", "name", "delete"};
constexpr std::array<std::string_view, DeckMenuRows> RowNames{"use",  "complete", "rename",
                                                              "copy", "new",      "delete"};
constexpr std::array<std::string_view, DeckOrders> OrderNames{"hp", "attack", "level", "number"};
constexpr std::array<std::string_view, 10> NewsNames{
    "",        "not_owned",   "too_many_copies", "deck_full",      "unfinished",
    "no_room", "deck_in_use", "completed",       "nothing_to_add", "now_in_use"};
constexpr std::array<std::string_view, 6> FaultNames{"",         "not_owned", "too_many_copies",
                                                     "too_many", "too_few",   "no_creature"};
constexpr std::array<std::string_view, 4> ReasonNames{"evolves_from", "evolves_into", "support",
                                                      "supports"};

// The builder being written and where to.
struct BuilderPage {
  ScreenSettings& out;
  const CardDeckMenu& menu;
  const CardDuelLook& look;
  const DeckPage& page = menu.page();

  void number(std::string_view name, double value) const {
    addSetting(out, std::format("card_deck.{}", name), value);
  }
  void flag(std::string_view name, bool value) const {
    out.push_back({.name = std::format("card_deck.{}", name), .value = value});
  }
  void text(std::string_view name, std::string_view value) const {
    addTextSetting(out, std::format("card_deck.{}", name), value);
  }
  // A card's face with how many the deck has of the ones it may have, and how many of them the
  // save lacks. One the card pack lacks has its number and no face.
  void card(const std::string& name, duel::CardId id) const {
    const bool known = menu.book().data().card(id) != nullptr;
    addCardSettings(out, std::format("card_deck.{}", name), menu.book().data(), look,
                    known ? id : -1);
    number(name + ".id", id);
    number(name + ".copies", duel::copiesIn(menu.deck(), id));
    number(name + ".usable", menu.book().usable(id));
    number(name + ".missing", menu.book().missing(menu.deck(), id));
  }
};

void writeDecks(const BuilderPage& page) {
  const duel::DeckShelf& shelf = page.menu.shelf();
  page.number("deck.count", static_cast<double>(shelf.decks().size()));
  page.number("deck.most", static_cast<double>(page.menu.book().rules().decks));
  page.number("deck.cursor", static_cast<double>(page.page.deck));
  page.number("deck.in_use", static_cast<double>(shelf.inUse()));
  for (std::size_t deck = 0; deck < shelf.decks().size(); ++deck) {
    const duel::NamedDeck& row = shelf.decks()[deck];
    page.text(std::format("deck.{}.name", deck), row.name);
    page.number(std::format("deck.{}.cards", deck), duel::cardsIn(row.cards));
    page.flag(std::format("deck.{}.ready", deck), page.menu.book().check(row.cards).ok());
  }
}

void writeFilters(const BuilderPage& page) {
  const DeckFilters& filters = page.page.filters;
  page.number("filter.cursor", static_cast<double>(page.page.filter));
  for (std::size_t type = 0; type < filters.types.size(); ++type) {
    page.flag(std::format("filter.type.{}", type), filters.types.at(type));
  }
  page.flag("filter.support", filters.support);
  page.number("filter.level", filters.level ? static_cast<double>(*filters.level) : -1);
  page.text("filter.order", nameOf(OrderNames, filters.order));
}

void writeCards(const BuilderPage& page) {
  const auto& cards = page.menu.cards();
  const std::size_t first = page.page.firstCard;
  const std::size_t shown = std::min(cards.size() - std::min(first, cards.size()), CardsShown);
  page.number("cards.total", static_cast<double>(cards.size()));
  page.number("cards.first", static_cast<double>(first));
  page.number("cards.shown", static_cast<double>(shown));
  page.number("cards.cursor",
              static_cast<double>(page.page.card - std::min(first, page.page.card)));
  for (std::size_t slot = 0; slot < shown; ++slot) {
    page.card(std::format("card.{}", slot), cards[first + slot]);
  }
}

void writePicked(const BuilderPage& page) {
  const auto picked = page.menu.picked();
  page.flag("picked", picked.has_value());
  if (!picked) {
    page.number("pair.count", 0);
    return;
  }
  page.card("picked", *picked);
  const auto pairs = page.menu.book().pairs(page.menu.deck(), *picked);
  page.number("pair.count", static_cast<double>(pairs.size()));
  for (std::size_t pair = 0; pair < pairs.size(); ++pair) {
    page.card(std::format("pair.{}", pair), pairs[pair].card);
    page.text(std::format("pair.{}.reason", pair), nameOf(ReasonNames, pairs[pair].reason));
  }
}

void writeStacks(const BuilderPage& page) {
  const DeckStacks& stacks = page.menu.stacks();
  page.number("stack.count", static_cast<double>(stacks.count()));
  page.number("stack.creatures", static_cast<double>(stacks.creatures.size()));
  page.number("stack.columns", static_cast<double>(stacks.columns()));
  page.number("stack.cursor", static_cast<double>(page.page.stack));
  for (std::size_t stack = 0; stack < stacks.count(); ++stack) {
    page.card(std::format("stack.{}", stack), stacks.at(stack));
  }
}

// What the deck adds up to and what it lacks.
void writeCounts(const BuilderPage& page) {
  const duel::CardCounts& deck = page.menu.deck();
  std::array<std::int32_t, duel::LevelCount> levels{};
  std::array<std::int32_t, duel::SpecialtyCount> types{};
  std::int32_t creatures = 0;
  for (const duel::CardId id : page.menu.stacks().creatures) {
    const duel::CreatureStats& creature = page.menu.book().data().card(id)->creature;
    const std::int32_t copies = duel::copiesIn(deck, id);
    creatures += copies;
    levels.at(static_cast<std::size_t>(creature.level)) += copies;
    types.at(creature.specialty) += copies;
  }
  const std::int32_t cards = duel::cardsIn(deck);
  page.number("size", static_cast<double>(duel::DeckSize));
  page.number("total", cards);
  page.number("creatures", creatures);
  page.number("support", cards - creatures);
  for (std::size_t level = 0; level < levels.size(); ++level) {
    page.number(std::format("level.{}", level), levels.at(level));
  }
  for (std::size_t type = 0; type < types.size(); ++type) {
    page.number(std::format("type.{}", type), types.at(type));
  }
  const duel::DeckCheck check = page.menu.book().check(deck);
  page.text("fault", nameOf(FaultNames, check.fault));
  page.number("fault.card", check.card);
  page.number("fault.count", check.count);
}

void writeDialog(const BuilderPage& page) {
  page.text("dialog", nameOf(DialogNames, page.page.dialog));
  page.number("dialog.cursor", static_cast<double>(page.page.row));
  page.text("name", page.page.name);
  page.number("menu.count", static_cast<double>(DeckMenuRows));
  for (std::size_t row = 0; row < DeckMenuRows; ++row) {
    page.text(std::format("menu.{}.id", row), RowNames.at(row));
    page.flag(std::format("menu.{}.enabled", row), page.menu.can(static_cast<DeckMenuRow>(row)));
  }
  page.text("note", nameOf(NewsNames, page.page.note.news));
  page.number("note.card", page.page.note.card);
  page.number("note.count", page.page.note.count);
}

} // namespace

ScreenSettings cardDeckSettings(const CardDeckMenu& menu, const CardDuelLook& look) {
  ScreenSettings out;
  const BuilderPage page{.out = out, .menu = menu, .look = look};
  page.flag("open", page.page.open);
  if (!page.page.open) {
    return out;
  }
  page.text("area", nameOf(AreaNames, page.page.area));
  writeDecks(page);
  writeFilters(page);
  writeCards(page);
  writePicked(page);
  writeStacks(page);
  writeCounts(page);
  writeDialog(page);
  return out;
}

} // namespace dwe::app
