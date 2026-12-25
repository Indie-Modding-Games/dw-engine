#include <doctest/doctest.h>

#include <algorithm>
#include <string>

#include "DeckDeskFixture.hpp"

using namespace dwe::app;
using namespace dwe::app::test;

TEST_CASE("the builder opens on the deck in use with the strongest card chosen") {
  OpenDesk open;
  CHECK(open.menu.page().open);
  CHECK(open.menu.page().area == DeckArea::Cards);
  CHECK(open.menu.cards().size() == 17);
  CHECK(open.menu.picked() == 0);
  open.act({"cancel"});
  CHECK_FALSE(open.menu.page().open);
}

TEST_CASE("the builder opens on a card asked for") {
  Desk desk;
  CardDeckMenu menu;
  REQUIRE(menu.open(desk, 12));
  CHECK(menu.picked() == 12);
  CHECK(menu.page().firstCard == 5);
}

TEST_CASE("a card goes in up to the copies owned and says why no more") {
  OpenDesk open;
  open.act({"confirm", "add", "add"});
  CHECK(open.copies(0) == 3);
  CHECK(open.menu.page().note.news == DeckNews::None);
  open.act({"add"});
  CHECK(open.copies(0) == 3);
  CHECK(open.menu.page().note.news == DeckNews::NotOwned);
  CHECK(open.menu.page().note.count == 3);
  open.act({"remove"});
  CHECK(open.copies(0) == 2);
  CHECK(open.desk.kept > 3);
}

TEST_CASE("a full deck takes no card") {
  OpenDesk open{finishedDeck()};
  open.act({"card:9", "add", "page_next", "add"});
  CHECK(dwe::game::card_duel::cardsIn(open.menu.deck()) == 30);
  CHECK(open.menu.page().note.news == DeckNews::DeckFull);
}

TEST_CASE("a page of cards turns whole") {
  OpenDesk open;
  open.act({"right", "page_next"});
  CHECK(open.menu.page().firstCard == 10);
  CHECK(open.menu.picked() == 11);
  open.act({"page_next", "page_previous"});
  CHECK(open.menu.page().firstCard == 0);
  CHECK(open.menu.picked() == 1);
}

TEST_CASE("the arrows go from the cards to the filters, the deck and back") {
  OpenDesk open;
  open.act({"right"});
  CHECK(open.menu.picked() == 1);
  open.act({"up"});
  CHECK(open.menu.page().area == DeckArea::Filters);
  open.act({"down", "down", "down"});
  CHECK(open.menu.page().area == DeckArea::Cards);
  CHECK(open.menu.picked() == 11);
  CHECK(open.menu.page().firstCard == 5);
  // Past the last column only a deck with cards takes the cursor.
  open.act({"right", "right", "right", "right"});
  CHECK(open.menu.page().area == DeckArea::Cards);
  open.act({"add", "right"});
  CHECK(open.menu.page().area == DeckArea::Deck);
  CHECK(open.menu.picked() == 100);
  open.act({"left"});
  CHECK(open.menu.page().area == DeckArea::Cards);
  open.act({"side", "remove"});
  CHECK(open.menu.page().area == DeckArea::Cards);
  CHECK(dwe::game::card_duel::cardsIn(open.menu.deck()) == 0);
}

TEST_CASE("the filters leave the cards of a type, of a level and the ones that are no creature") {
  OpenDesk open;
  open.act({"filter:1"});
  CHECK(open.menu.cards().size() == 7);
  CHECK(std::ranges::all_of(open.menu.cards(),
                            [](dwe::game::card_duel::CardId card) { return card % 2 == 1; }));
  open.act({"filter:1", "filter:5"});
  CHECK(open.menu.cards().size() == 3);
  open.act({"filter:5", "filter:6"});
  CHECK(open.menu.page().filters.level == dwe::game::card_duel::Level::First);
  CHECK(open.menu.cards().size() == 10);
  open.act({"filter:6"});
  CHECK(open.menu.cards().size() == 4);
}

TEST_CASE("a second click on a card puts it in and on a card of the deck takes it out") {
  OpenDesk open;
  open.act({"card:3"});
  CHECK(open.copies(3) == 0);
  open.act({"card:3"});
  CHECK(open.copies(3) == 1);
  open.act({"stack:0"});
  CHECK(open.menu.page().area == DeckArea::Deck);
  CHECK(open.copies(3) == 1);
  open.act({"stack:0"});
  CHECK(open.copies(3) == 0);
}

TEST_CASE("the free places fill by themselves and a full deck has nothing to add") {
  OpenDesk open;
  open.act({"complete"});
  CHECK(dwe::game::card_duel::cardsIn(open.menu.deck()) == 30);
  CHECK(open.menu.page().note.news == DeckNews::Completed);
  CHECK(open.menu.page().note.count == 30);
  open.act({"complete"});
  CHECK(open.menu.page().note.news == DeckNews::NothingToAdd);
}

TEST_CASE("an unfinished deck is kept and not used, and the one in use is not deleted") {
  OpenDesk open{finishedDeck()};
  open.act({"new", "add"});
  CHECK(open.menu.page().deck == 1);
  // The menu's first row uses the deck.
  open.act({"menu", "confirm"});
  CHECK(open.menu.page().note.news == DeckNews::Unfinished);
  CHECK(open.menu.shelf().inUse() == 0);
  open.act({"complete", "menu", "confirm"});
  CHECK(open.menu.page().note.news == DeckNews::NowInUse);
  CHECK(open.menu.shelf().inUse() == 1);
  open.act({"menu", "row:5"});
  CHECK(open.menu.page().note.news == DeckNews::DeckInUse);
  CHECK(open.menu.page().dialog == DeckDialog::None);
}

TEST_CASE("deleting a deck asks first") {
  OpenDesk open{finishedDeck()};
  open.act({"menu", "row:3"});
  CHECK(open.menu.shelf().decks().size() == 2);
  open.act({"menu", "row:5"});
  CHECK(open.menu.page().dialog == DeckDialog::Delete);
  open.act({"confirm"});
  CHECK(open.menu.shelf().decks().size() == 2);
  open.act({"menu", "row:5", "down", "confirm"});
  CHECK(open.menu.shelf().decks().size() == 1);
  CHECK(open.menu.page().deck == 0);
}

TEST_CASE("a fourth deck has no room") {
  OpenDesk open;
  open.act({"new", "new"});
  CHECK(open.menu.page().deck == 2);
  open.act({"new"});
  CHECK(open.menu.page().note.news == DeckNews::NoRoomForDeck);
  CHECK(open.menu.page().note.count == 3);
  open.act({"deck_next"});
  CHECK(open.menu.page().deck == 0);
}

TEST_CASE("a name is typed, erased and kept with Enter, and a letter that confirms only writes") {
  OpenDesk open;
  open.act({"rename"});
  REQUIRE(open.menu.takesText());
  open.menu.type("f", false);
  open.act({"confirm"});
  CHECK(open.menu.takesText());
  CHECK(open.menu.page().name == "f");
  open.act({"erase"});
  open.menu.type("Fuego largo", false);
  CHECK(open.menu.page().name == "Fuego la");
  open.menu.type("", true);
  open.act({"confirm"});
  CHECK_FALSE(open.menu.takesText());
  CHECK(open.menu.shelf().decks()[0].name == "Fuego la");
}

TEST_CASE("a ready name is one press and leaving keeps the name there was") {
  OpenDesk open;
  open.act({"rename", "name:Hielo"});
  CHECK(open.menu.shelf().decks()[0].name == "Hielo");
  open.act({"rename"});
  open.menu.type("x", false);
  open.act({"cancel"});
  CHECK(open.menu.page().open);
  CHECK(open.menu.shelf().decks()[0].name == "Hielo");
}

TEST_CASE("a card that goes well with the chosen one is a click away") {
  OpenDesk open;
  open.act({"card:4"});
  const auto pairs = open.menu.book().pairs(open.menu.deck(), 4);
  REQUIRE_FALSE(pairs.empty());
  open.act({"filter:5", "filter:5", "card:4", "pair:0"});
  CHECK(open.menu.picked() == pairs.front().card);
}

TEST_CASE("a deck with cards the pack lacks opens, says so and lets them out") {
  OpenDesk open{{{0, 2}, {900, 2}}};
  REQUIRE(open.menu.stacks().count() == 2);
  CHECK(open.menu.stacks().at(1) == 900);
  open.act({"stack:1", "remove", "remove"});
  CHECK(open.copies(900) == 0);
  CHECK(open.menu.page().open);
}
