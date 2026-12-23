#include <CardTable.hpp>
#include <InventoryCardShop.hpp>
#include <InventoryCards.hpp>
#include <RulesetRandom.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <iterator>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "CardFixture.hpp"

namespace {

using dwe::assets::CardTable;
using dwe::game::inventory::CardCollection;
using dwe::game::inventory::CardRules;
using dwe::game::inventory::CardStockRules;
using dwe::game::inventory::rollCardStock;
using dwe::game::inventory::SoldCard;
using dwe::game::inventory::testing::testCard;
using dwe::ruleset::Random;

// Made-up cards: 1 of rarity 0 (price 500), 2 of rarity 1 (price 50), at most 3 copies.
constexpr std::int32_t ShopMaxCopies = 3;
constexpr std::int32_t RarePrice = 500;
constexpr std::int32_t CommonPrice = 50;

CardCollection shopCollection() {
  CardTable table{.prices = {RarePrice, CommonPrice}, .cards = {testCard(1, 0), testCard(2, 1)}};
  return CardCollection{
      CardRules{
          .maxCopies = ShopMaxCopies, .firstListed = 1, .lastListed = 3, .pack = {}, .lines = {}},
      std::move(table)};
}

} // namespace

TEST_CASE("a new day's card stock rolls each slot in the range and skips the skipped cards") {
  const CardStockRules rules{.size = 6, .first = 1, .last = 64, .skipped = {4}};
  Random random = Random::original(0x1234);
  Random replay = Random::original(0x1234);
  const std::vector<std::int32_t> stock = rollCardStock(rules, random);
  REQUIRE(stock.size() == 6);
  // dailyPStatTrigger: randomLimit(0x40) + 1 per slot, again while it is card 4.
  for (const std::int32_t card : stock) {
    std::int32_t expected = 0;
    do {
      expected = 1 + replay.below(64);
    } while (expected == 4);
    CHECK(card == expected);
  }
  CHECK(random.state() == replay.state());
}

TEST_CASE("a new day's stock holds each card once while the range has another") {
  // Cards 2 and 3 only: the original's check compares the slot with itself and can repeat a card.
  CardStockRules rules{.size = 2, .first = 1, .last = 3, .skipped = {1}};
  for (std::uint32_t seed = 1; seed < 64; ++seed) {
    Random random{seed};
    const std::vector<std::int32_t> stock = rollCardStock(rules, random);
    REQUIRE(stock.size() == 2);
    CHECK(stock[0] != stock[1]);
  }
  // More slots than good cards: once every card is in, the rest repeat instead of rolling forever.
  rules = {.size = 3, .first = 1, .last = 3, .skipped = {1}};
  Random random{9};
  const std::vector<std::int32_t> stock = rollCardStock(rules, random);
  REQUIRE(stock.size() == 3);
  CHECK(stock[0] != stock[1]);
  CHECK(rollCardStock({.size = 3, .first = 1, .last = 2, .skipped = {1}}, random) ==
        std::vector<std::int32_t>{2, 2, 2});
  // A range with nothing to roll gives no stock instead of rolling forever.
  CHECK(rollCardStock({.size = 3, .first = 1, .last = 1, .skipped = {1}}, random).empty());
}

TEST_CASE("the buy list prices each card and tells what the player can buy") {
  CardCollection cards = shopCollection();
  REQUIRE(cards.giveCopy(2));
  const auto offers = cardOffers({1, SoldCard, 2, 9}, cards, CommonPrice);
  REQUIRE(offers.size() == 4);
  // Card 1 costs more than the money; card 2 is held already; card 9 is not in the table.
  CHECK(offers[0].card == 1);
  CHECK(offers[0].price == RarePrice);
  CHECK_FALSE(offers[0].buyable);
  CHECK(offers[0].unheld);
  CHECK(offers[1].card == SoldCard);
  CHECK(offers[2].buyable);
  CHECK_FALSE(offers[2].unheld);
  CHECK(offers[3].card == SoldCard);
  CHECK(hasCardOnSale(offers));
  CHECK_FALSE(hasCardOnSale(cardOffers({SoldCard, SoldCard}, cards, RarePrice)));
  // A card at the most copies cannot be bought.
  REQUIRE(cards.giveCopy(2));
  REQUIRE(cards.giveCopy(2));
  CHECK_FALSE(cardOffers({2}, cards, RarePrice)[0].buyable);
}

TEST_CASE("the shop buys a card for half its price and the copies sold leave") {
  CardCollection cards = shopCollection();
  CHECK(cardSellPrice(cards, 1, 2) == RarePrice / 2);
  CHECK_FALSE(cardSellPrice(cards, 9, 2).has_value());
  REQUIRE(cards.giveCopy(1));
  REQUIRE(cards.giveCopy(1));
  CHECK_FALSE(cards.sellCopies(1, 3));
  CHECK(cards.sellCopies(1, 2));
  CHECK(cards.copies(1) == 0);
  CHECK_FALSE(cards.sellCopies(9, 1));
}

TEST_CASE("the sell list has one row per listed card, empty for the ones not held") {
  CardCollection cards = shopCollection();
  REQUIRE(cards.giveCopy(2));
  const auto rows = cardSaleRows(cards);
  REQUIRE(rows.size() == 3);
  CHECK_FALSE(rows[0].has_value());
  REQUIRE(rows[1].has_value());
  CHECK(rows[1]->card == 2);
  CHECK(rows[1]->copies == 1);
  CHECK_FALSE(rows[2].has_value());
}

namespace {

// A table shaped as the original's: 66 cards in number order, grouped by rarity as CARD_DATA (the
// first and the last of rarity 5, which no roll gives), and the original's roll.
CardCollection originalLikeCards() {
  constexpr std::array<std::pair<std::int32_t, std::int32_t>, 7> Groups{
      {{5, 1}, {0, 5}, {1, 20}, {2, 25}, {3, 10}, {4, 4}, {5, 1}}};
  CardTable table{.prices = {}, .cards = {}};
  std::int32_t index = 0;
  for (const auto& [rarity, count] : Groups) {
    for (std::int32_t card = 0; card < count; ++card) {
      table.cards.push_back(testCard(index++, rarity));
    }
  }
  return CardCollection{
      CardRules{.maxCopies = 9,
                .firstListed = 1,
                .lastListed = 64,
                .pack = {.draws = 3, .rarityRoll = 100, .rarityBelow = {1, 5, 20, 50}},
                .lines = {}},
      std::move(table)};
}

constexpr std::int32_t FromPacks = 64;

std::int32_t differentCards(const CardCollection& cards) {
  return static_cast<std::int32_t>(cards.heldCards().size());
}

// Packs of three until every card a pack can give is there; the last card is one missing or not.
std::int32_t packsToAll(std::uint64_t seed) {
  CardCollection cards = originalLikeCards();
  Random random{seed};
  std::int32_t packs = 0;
  while (differentCards(cards) < FromPacks) {
    const std::int32_t before = differentCards(cards);
    static_cast<void>(cards.drawPackCard(random));
    static_cast<void>(cards.drawPackCard(random));
    const auto last = cards.drawMissingCard(random);
    REQUIRE(last.has_value());
    CHECK((last->copiesBefore == 0 || differentCards(cards) == FromPacks));
    CHECK((differentCards(cards) > before));
    ++packs;
  }
  return packs;
}

} // namespace

TEST_CASE("a pack draws the cards the original drew from the same generator state") {
  CardCollection cards = originalLikeCards();
  // Measured on the original (rollCard's entry, libc rand state at 0x80009010; 2026-10-30): the
  // first draw of a pack came from 0xCF0A481B and gave card 0x3D, the second from 0x0589E791 and
  // gave card 0x40.
  Random first = Random::original(0xCF0A481B);
  const auto drawnFirst = cards.drawPackCard(first);
  REQUIRE(drawnFirst.has_value());
  CHECK(drawnFirst->card == 0x3D);
  Random second = Random::original(0x0589E791);
  const auto drawnSecond = cards.drawPackCard(second);
  REQUIRE(drawnSecond.has_value());
  CHECK(drawnSecond->card == 0x40);
}

TEST_CASE("the original's draw rolls a rarity and then a card, and nothing else") {
  CardCollection cards = originalLikeCards();
  Random random{20261222};
  Random reference{20261222};
  constexpr std::array<std::int32_t, 4> Bounds{1, 5, 20, 50};
  for (std::int32_t draw = 0; draw < 2000; ++draw) {
    const std::int32_t roll = reference.below(100);
    const auto rarity = static_cast<std::int32_t>(
        std::ranges::count_if(Bounds, [roll](std::int32_t bound) { return roll >= bound; }));
    std::vector<std::int32_t> candidates;
    for (const auto& card : cards.table().cards) {
      if (card.rarity == rarity) {
        candidates.push_back(card.index);
      }
    }
    const auto expected = candidates.at(
        static_cast<std::size_t>(reference.below(static_cast<std::int32_t>(candidates.size()))));
    const auto drawn = cards.drawPackCard(random);
    REQUIRE(drawn.has_value());
    CHECK(drawn->card == expected);
    CHECK(random.state() == reference.state());
  }
}

TEST_CASE("with one card always new the 64 cards of the packs take about 48 packs") {
  constexpr std::int32_t Runs = 200;
  std::int32_t packs = 0;
  for (std::int32_t run = 0; run < Runs; ++run) {
    packs += packsToAll(static_cast<std::uint64_t>(run));
  }
  CHECK(static_cast<double>(packs) / Runs == doctest::Approx(48).epsilon(0.03));
}

TEST_CASE("a card whose last copy was handed in is not a new one again") {
  for (std::uint64_t seed = 0; seed < 50; ++seed) {
    CardCollection cards = originalLikeCards();
    Random random{seed};
    const auto first = cards.drawMissingCard(random);
    REQUIRE(first.has_value());
    CHECK(first->isNew);
    REQUIRE(cards.takeCopy(first->card));
    CHECK(cards.state().obtained.contains(first->card));
    while (std::ssize(cards.state().obtained) < FromPacks) {
      const auto next = cards.drawMissingCard(random);
      REQUIRE(next.has_value());
      CHECK(next->isNew);
      CHECK(next->card != first->card);
    }
    const auto plain = cards.drawMissingCard(random);
    REQUIRE(plain.has_value());
    CHECK_FALSE(plain->isNew);
  }
}

TEST_CASE("the cards a state holds count as obtained, and ones past the table are dropped") {
  CardCollection cards = originalLikeCards();
  cards.restore({.copies = {0, 2, 0, 1}, .obtained = {2, 9999}});
  CHECK(cards.state().obtained == std::set<std::int32_t>{1, 2, 3});
}

TEST_CASE("once no card of the packs is missing the last card is a plain draw") {
  CardCollection cards = originalLikeCards();
  for (std::int32_t card = 1; card <= FromPacks; ++card) {
    CHECK(cards.giveCopy(card));
  }
  Random random{7};
  Random reference{7};
  CardCollection other = originalLikeCards();
  const auto missing = cards.drawMissingCard(random);
  const auto plain = other.drawPackCard(reference);
  REQUIRE(missing.has_value());
  REQUIRE(plain.has_value());
  CHECK(missing->card == plain->card);
  CHECK(random.state() == reference.state());
}
