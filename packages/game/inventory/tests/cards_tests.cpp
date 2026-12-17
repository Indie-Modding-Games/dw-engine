#include <CardTable.hpp>
#include <InventoryCards.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <utility>

#include "CardFixture.hpp"

namespace {

using dwe::assets::CardTable;
using dwe::game::inventory::CardCollection;
using dwe::game::inventory::CardRules;
using dwe::game::inventory::testing::testCard;

// Made-up cards: numbers 1 and 2, and a limit of 3 copies.
constexpr std::int32_t CardsMaxCopies = 3;

CardCollection cardsCollection() {
  CardTable table{.prices = {}, .cards = {testCard(1, 0), testCard(2, 0)}};
  return CardCollection{
      CardRules{
          .maxCopies = CardsMaxCopies, .firstListed = 1, .lastListed = 2, .pack = {}, .lines = {}},
      std::move(table)};
}

} // namespace

TEST_CASE("a script gives copies of a card up to the limit") {
  CardCollection cards = cardsCollection();
  for (std::int32_t given = 0; given < CardsMaxCopies + 2; ++given) {
    CHECK(cards.giveCopy(2));
  }
  CHECK(cards.copies(2) == CardsMaxCopies);
  CHECK(cards.copies(1) == 0);
}

TEST_CASE("a script takes copies of a card down to none") {
  CardCollection cards = cardsCollection();
  CHECK(cards.giveCopy(1));
  CHECK(cards.takeCopy(1));
  CHECK(cards.takeCopy(1));
  CHECK(cards.copies(1) == 0);
}

TEST_CASE("a script cannot give or take a card the table does not have") {
  CardCollection cards = cardsCollection();
  CHECK_FALSE(cards.giveCopy(7));
  CHECK_FALSE(cards.takeCopy(-1));
  CHECK(cards.state().copies.empty());
}
