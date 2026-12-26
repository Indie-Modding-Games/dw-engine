#include <CardDecks.hpp>
#include <CardDuelAdapter.hpp>
#include <CoreYaml.hpp>
#include <GameSession.hpp>
#include <SaveFile.hpp>

#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "CardPackRig.hpp"
#include "SessionRig.hpp"
#include "adapter_fixture.hpp"
#include "session_fixture.hpp"

namespace {

namespace duel = dwe::game::card_duel;
namespace session = dwe::session;
using session::testing::CardPack;
using session::testing::errorOf;
using session::testing::TestPacks;
using session::testing::session_rig::throughText;

struct Decks {
  std::unique_ptr<session::GameSession> session;
  session::CardDuelAdapter* duels = nullptr;
  session::CardDecks* decks = nullptr;
};

// A new game with the card duels and, unless `before`, the player's decks, as today's game has
// them; `before` is the game from before the decks.
Decks play(const TestPacks& packs, const CardPack& cards, bool before = false) {
  std::vector<std::unique_ptr<session::SessionSystem>> systems;
  Decks made;
  made.duels = session::testing::addCardSystems(systems, packs, cards).duels;
  if (!before) {
    made.decks = session::testing::adopt(systems, std::make_unique<session::CardDecks>(made.duels));
  }
  made.session = session::testing::newGameWith(packs, std::move(systems), nullptr, 3);
  return made;
}

dwe::game::save::SaveFile saved(const Decks& game) {
  auto file = game.session->saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  return throughText(*file);
}

void load(Decks& game, const dwe::game::save::SaveFile& file) {
  const auto read = game.session->saves().loadFile(file);
  REQUIRE_MESSAGE(read.has_value(), errorOf(read));
}

} // namespace

TEST_CASE("without the card pack there is no deck to build") {
  const TestPacks packs;
  const CardPack none{false};
  Decks game = play(packs, none);
  CHECK_FALSE(game.decks->rulebook());
  CHECK(game.decks->shelf().empty());
  game.decks->keep();
  CHECK_FALSE(game.duels->record().deck());
}

TEST_CASE("the deck of a save from before the decks is deck 1 and stays in use") {
  const TestPacks packs;
  const CardPack cards;
  Decks before = play(packs, cards, true);
  REQUIRE(before.duels->playerDeck());
  const auto file = saved(before);
  REQUIRE_FALSE(file.sections.contains(session::CardDecks::SaveName));

  Decks game = play(packs, cards);
  load(game, file);
  const duel::DeckShelf& shelf = game.decks->shelf();
  REQUIRE(shelf.decks().size() == 1);
  CHECK(shelf.inUse() == 0);
  CHECK(shelf.decks()[0].name.empty());
  CHECK(shelf.decks()[0].cards == duel::countCards(*before.duels->record().deck()));
  CHECK(game.duels->record().deck() == before.duels->record().deck());
  CHECK(game.duels->record().collection() == before.duels->record().collection());
}

TEST_CASE("a new game starts with the lent deck, and the cards that came with it") {
  const TestPacks packs;
  const CardPack cards;
  Decks game = play(packs, cards);
  const duel::DeckShelf& shelf = game.decks->shelf();
  REQUIRE(shelf.decks().size() == 1);
  const auto book = game.decks->rulebook();
  REQUIRE(book);
  CHECK(duel::cardsIn(shelf.decks()[0].cards) == static_cast<std::int32_t>(duel::DeckSize));
  CHECK(book->owned() == shelf.decks()[0].cards);
}

TEST_CASE("the decks, their names and the one in use go through a save") {
  const TestPacks packs;
  const CardPack cards;
  Decks game = play(packs, cards);
  const auto rules = game.decks->rulebook()->rules();
  duel::DeckShelf& shelf = game.decks->shelf();
  shelf.copy(0, rules);
  shelf.add({}, rules);
  shelf.rename(1, "a: \"ñ\" #1", rules);
  shelf.rename(2, "007", rules);
  shelf.use(1);

  Decks loaded = play(packs, cards);
  load(loaded, saved(game));
  CHECK(loaded.decks->shelf() == shelf);
  CHECK(loaded.decks->shelf().decks()[2].name == "007");
  CHECK(loaded.decks->shelf().inUse() == 1);

  Decks fresh = play(packs, cards);
  CHECK(fresh.decks->shelf().decks().size() == 1);
}

TEST_CASE("the duels play the deck in use as it was when it could last duel") {
  const TestPacks packs;
  const CardPack cards;
  Decks game = play(packs, cards);
  duel::CardCounts& deck = *game.decks->shelf().cards(0);
  for (duel::CardId card = 0; card < 4; ++card) {
    for (int copy = 0; copy < 4; ++copy) {
      game.duels->record().addCard(card);
    }
  }
  const auto removed = deck.begin()->first;
  const auto first = *game.duels->record().deck();
  --deck.at(removed);
  game.decks->keep();
  CHECK(*game.duels->record().deck() == first);

  const auto book = game.decks->rulebook();
  duel::CardId added = 0;
  while (added == removed || !book->checkAdd(deck, added).ok()) {
    ++added;
  }
  ++deck[added];
  REQUIRE(book->check(deck).ok());
  game.decks->keep();
  CHECK(*game.duels->record().deck() == duel::cardList(deck));
  CHECK(*game.duels->playerDeck() == duel::cardList(deck));
}

TEST_CASE("a game from before the decks reads the save and duels with the deck in use") {
  const TestPacks packs;
  const CardPack cards;
  Decks game = play(packs, cards);
  game.decks->shelf();
  game.decks->keep();
  Decks before = play(packs, cards, true);
  load(before, saved(game));
  CHECK(before.duels->record().deck() == game.duels->record().deck());
}

TEST_CASE("a deck with cards the save no longer owns or the pack lacks opens with them marked") {
  const TestPacks packs;
  const CardPack cards;
  Decks game = play(packs, cards);
  game.decks->shelf();
  auto file = saved(game);
  auto decks =
      dwe::core::parseYaml("{decks: [{name: Old, cards: [[0, 4], [900, 2], [3, 0]]}], in_use: 5}");
  REQUIRE(decks);
  file.sections.at(std::string{session::CardDecks::SaveName}).state = *decks;
  load(game, file);
  const duel::DeckShelf& shelf = game.decks->shelf();
  CHECK(shelf.inUse() == 0);
  CHECK(shelf.decks()[0].cards == duel::CardCounts{{0, 4}, {900, 2}});
  const auto book = game.decks->rulebook();
  CHECK(book->missing(shelf.decks()[0].cards, 900) == 2);
  CHECK(book->check(shelf.decks()[0].cards).fault == duel::DeckFault::NotOwned);
}
