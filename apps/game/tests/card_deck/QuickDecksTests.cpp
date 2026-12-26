#include <TempFolder.hpp>

#include <doctest/doctest.h>

#include <array>
#include <fstream>

#include "DeckDeskFixture.hpp"
#include "card_deck/QuickDecks.hpp"

using namespace dwe::app;
using namespace dwe::app::test;

namespace {

struct Mode {
  dwe::game::card_duel::CardDuelData data = deskCards();
  std::array<dwe::game::card_duel::CardId, dwe::game::card_duel::DeckSize> starter =
      dwe::game::card_duel::cardList(finishedDeck());

  [[nodiscard]] QuickDecks decks(std::optional<std::filesystem::path> file) const {
    return {data, deskRules(), starter, std::move(file)};
  }
};

} // namespace

TEST_CASE("the card mode starts with the starter deck and every card to build with") {
  const Mode mode;
  QuickDecks decks = mode.decks(std::nullopt);
  REQUIRE(decks.shelf().decks().size() == 1);
  CHECK(decks.shelf().decks()[0].cards == finishedDeck());
  CHECK(decks.playing() == mode.starter);
  CHECK(decks.rulebook()->usable(13) == 4);
}

TEST_CASE("the card mode's decks are there the next time") {
  const dwe::test_support::TempFolder folder;
  const std::filesystem::path file = folder.path() / "card_decks.yaml";
  const Mode mode;
  dwe::game::card_duel::CardCounts other = finishedDeck();
  other.erase(0);
  other[13] = 3;
  {
    QuickDecks decks = mode.decks(file);
    decks.shelf().rename(0, "Hielo", deskRules());
    *decks.shelf().cards(0) = other;
    decks.keep();
    // An unfinished deck stays as it is, and the duels go on with the one before.
    decks.shelf().cards(0)->erase(13);
    decks.keep();
  }
  QuickDecks decks = mode.decks(file);
  CHECK(decks.shelf().decks()[0].name == "Hielo");
  CHECK(dwe::game::card_duel::cardsIn(decks.shelf().decks()[0].cards) == 27);
  CHECK(decks.playing() == dwe::game::card_duel::cardList(other));
}

TEST_CASE("a broken file of decks leaves the starter one") {
  const dwe::test_support::TempFolder folder;
  const std::filesystem::path file = folder.path() / "card_decks.yaml";
  std::ofstream{file} << "shelf: [";
  const Mode mode;
  CHECK(mode.decks(file).playing() == mode.starter);
}
