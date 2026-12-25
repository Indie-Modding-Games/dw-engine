#include <CardDeckShelf.hpp>

#include <doctest/doctest.h>

#include <string>

namespace {

using namespace dwe::game::card_duel;

CardDeckRules threeDecks() {
  CardDeckRules rules;
  rules.decks = 3;
  rules.nameLength = 5;
  return rules;
}

} // namespace

TEST_CASE("the shelf keeps as many decks as the rules allow") {
  const CardDeckRules rules = threeDecks();
  DeckShelf shelf;
  CHECK(shelf.empty());
  CHECK(shelf.add({.name = "", .cards = {{1, 2}}}, rules) == 0);
  CHECK(shelf.copy(0, rules) == 1);
  CHECK(shelf.decks()[1] == shelf.decks()[0]);
  CHECK_FALSE(shelf.copy(7, rules));
  CHECK(shelf.add({}, rules) == 2);
  CHECK_FALSE(shelf.add({}, rules));
  CHECK_FALSE(shelf.copy(0, rules));
}

TEST_CASE("changing a copy leaves the first deck alone") {
  const CardDeckRules rules = threeDecks();
  DeckShelf shelf;
  shelf.add({.name = "", .cards = {{1, 2}}}, rules);
  shelf.copy(0, rules);
  (*shelf.cards(1))[1] = 1;
  CHECK(copiesIn(shelf.decks()[0].cards, 1) == 2);
  CHECK(shelf.cards(2) == nullptr);
}

TEST_CASE("the deck in use is not deleted, and stays in use when one before it goes") {
  const CardDeckRules rules = threeDecks();
  DeckShelf shelf{{{.name = "a", .cards = {}}, {.name = "b", .cards = {}}}, 1};
  CHECK(shelf.remove(1) == ShelfFault::InUse);
  CHECK(shelf.remove(4) == ShelfFault::NoDeck);
  CHECK(shelf.remove(0) == ShelfFault::None);
  CHECK(shelf.inUse() == 0);
  CHECK(shelf.decks()[0].name == "b");
  CHECK(shelf.remove(0) == ShelfFault::InUse);
  shelf.add({}, rules);
  CHECK(shelf.use(1) == ShelfFault::None);
  CHECK(shelf.use(2) == ShelfFault::NoDeck);
  CHECK(shelf.inUse() == 1);
}

TEST_CASE("a name loses the spaces around it and the letters past the limit") {
  const CardDeckRules rules = threeDecks();
  DeckShelf shelf{{NamedDeck{}}, 9};
  CHECK(shelf.inUse() == 0);
  CHECK(shelf.rename(0, "  ab ", rules) == ShelfFault::None);
  CHECK(shelf.decks()[0].name == "ab");
  shelf.rename(0, "ñandúes", rules);
  CHECK(shelf.decks()[0].name == "ñandú");
  shelf.rename(0, "abcd efgh", rules);
  CHECK(shelf.decks()[0].name == "abcd");
  shelf.rename(0, "   ", rules);
  CHECK(shelf.decks()[0].name.empty());
  CHECK(shelf.rename(1, "x", rules) == ShelfFault::NoDeck);
}
