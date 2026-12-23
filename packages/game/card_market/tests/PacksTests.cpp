#include <CardMarketPacks.hpp>
#include <RulesetRandom.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

#include "MarketFixture.hpp"

using namespace dwe::game::card_market;
using namespace dwe::game::card_market::testing;
using dwe::ruleset::Random;

namespace {

constexpr std::uint64_t Seed = 20261222;
constexpr std::int32_t ManyPacks = 200'000;

struct Measured {
  std::array<double, Rarities> best{};
  std::array<double, Rarities> cards{};
  std::vector<std::int32_t> gaps;
  std::int32_t longestWithoutS = 0;
  std::int32_t featured = 0;
};

Measured measure(const PackDef& pack, std::int32_t packs) {
  const PackRoller roller = originalRoller();
  Random random{Seed};
  PackCounters counters;
  Measured measured;
  double cards = 0;
  std::int32_t gap = 0;
  std::int32_t withoutS = 0;
  for (std::int32_t i = 0; i < packs; ++i) {
    const std::vector<PackedCard> opened = roller.open(pack, counters, random);
    ++gap;
    ++withoutS;
    for (const PackedCard& card : opened) {
      ++measured.cards.at(indexOf(card.rarity));
      ++cards;
      measured.featured += card.featured ? 1 : 0;
    }
    const Rarity best = std::ranges::max(opened, {}, &PackedCard::rarity).rarity;
    ++measured.best.at(indexOf(best));
    if (best == Rarity::Ss) {
      measured.gaps.push_back(gap);
      gap = 0;
    }
    if (best >= Rarity::S) {
      withoutS = 0;
    }
    measured.longestWithoutS = std::max(measured.longestWithoutS, withoutS);
  }
  for (double& share : measured.best) {
    share *= 100.0 / packs;
  }
  for (double& share : measured.cards) {
    share *= 100.0 / cards;
  }
  std::ranges::sort(measured.gaps);
  return measured;
}

std::int32_t quantile(const std::vector<std::int32_t>& sorted, double part) {
  return sorted.at(static_cast<std::size_t>(static_cast<double>(sorted.size()) * part));
}

} // namespace

TEST_CASE("many packs give the approved rates") {
  const Measured measured = measure(packNamed("fire"), ManyPacks);
  CHECK(measured.best.at(indexOf(Rarity::R)) == doctest::Approx(67.9).epsilon(0.01));
  CHECK(measured.best.at(indexOf(Rarity::S)) == doctest::Approx(26.1).epsilon(0.02));
  CHECK(measured.best.at(indexOf(Rarity::Ss)) == doctest::Approx(6.0).epsilon(0.03));
  CHECK(measured.cards.at(indexOf(Rarity::C)) == doctest::Approx(56.4).epsilon(0.01));
  CHECK(measured.cards.at(indexOf(Rarity::R)) == doctest::Approx(37.2).epsilon(0.01));
  CHECK(measured.cards.at(indexOf(Rarity::S)) == doctest::Approx(5.2).epsilon(0.02));
  CHECK(measured.cards.at(indexOf(Rarity::Ss)) == doctest::Approx(1.2).epsilon(0.03));
  CHECK(quantile(measured.gaps, 0.5) == 20);
  CHECK(quantile(measured.gaps, 0.95) == 25);
  CHECK(measured.gaps.back() <= standardRoll().pity->ssSureAt);
  CHECK(measured.longestWithoutS < standardRoll().pity->sWithin);
}

TEST_CASE("the long-run odds the menu shows are those of the roll") {
  const LongRunOdds odds = longRunOdds(standardRoll());
  const Measured measured = measure(packNamed("ice"), ManyPacks);
  for (std::size_t rarity = 0; rarity < Rarities; ++rarity) {
    CHECK(odds.best.at(rarity) == doctest::Approx(measured.best.at(rarity)).epsilon(0.03));
    CHECK(odds.cards.at(rarity) == doctest::Approx(measured.cards.at(rarity)).epsilon(0.03));
  }
  CHECK(odds.packsPerSs == doctest::Approx(16.6).epsilon(0.01));
}

TEST_CASE("the odds of the last card follow the counters") {
  const PackRoll& roll = standardRoll();
  CHECK(lastCardOdds(roll, {}) == PerRarity{0, 79, 18, 3});
  CHECK(lastCardOdds(roll, {.sinceS = 4}) == PerRarity{0, 0, 97, 3});
  CHECK(lastCardOdds(roll, {.sinceSs = 18}) == PerRarity{0, 79, 18, 3});
  CHECK(lastCardOdds(roll, {.sinceSs = 19}) == PerRarity{0, 70, 18, 12});
  CHECK(lastCardOdds(roll, {.sinceSs = 28}) == PerRarity{0, 0, 7, 93});
  CHECK(lastCardOdds(roll, {.sinceSs = 29}) == PerRarity{0, 0, 0, 100});
  CHECK(packsToSureS(roll, {.sinceS = 3}) == 2);
  CHECK(packsToSureSs(roll, {.sinceSs = 14}) == 16);
}

TEST_CASE("a pack holds five cards of its set, the last one the best odds") {
  const PackRoller roller = originalRoller();
  Random random{Seed};
  PackCounters counters;
  const PackDef& pack = packNamed("nature");
  for (std::int32_t i = 0; i < 500; ++i) {
    const auto cards = roller.open(pack, counters, random);
    REQUIRE(cards.size() == 5);
    CHECK(cards.at(3).rarity == Rarity::R);
    CHECK(cards.at(4).rarity >= Rarity::R);
    CHECK(cards.front().card < FirstOption);
    for (const PackedCard& card : cards) {
      CHECK(originalRules().setOf(card.card) == pack.sets.front());
      CHECK(originalRules().rarityOf(card.card) == card.rarity);
    }
  }
  CHECK(counters.opened == 500);
}

TEST_CASE(
    "after another SS the next one is the featured card, and then the featured card changes") {
  const PackRoller roller = originalRoller();
  const PackDef& pack = packNamed("darkness");
  Random random{Seed};
  PackCounters counters;
  std::int32_t featured = 0;
  std::int32_t all = 0;
  bool another = false;
  for (std::int32_t i = 0; i < 20'000; ++i) {
    const auto wanted = roller.featured(pack.sets.front(), counters);
    const PackedCard last = roller.open(pack, counters, random).back();
    if (last.rarity != Rarity::Ss) {
      continue;
    }
    ++all;
    featured += last.featured ? 1 : 0;
    CHECK(last.featured == (last.card == wanted));
    CHECK((!another || last.featured));
    another = !last.featured;
    CHECK(counters.featuredSure == another);
    CHECK((roller.featured(pack.sets.front(), counters) != wanted) == last.featured);
  }
  // Half at once and the rest one SS later: two of every three.
  CHECK(static_cast<double>(featured) / all == doctest::Approx(2.0 / 3).epsilon(0.05));
}

TEST_CASE("the same seed opens the same packs") {
  const PackRoller roller = originalRoller();
  const auto open = [&roller] {
    Random random{Seed};
    PackCounters counters;
    std::vector<PackedCard> cards;
    for (std::int32_t i = 0; i < 30; ++i) {
      const auto pack = roller.open(packNamed("rare"), counters, random);
      cards.insert(cards.end(), pack.begin(), pack.end());
    }
    cards.push_back(roller.boxCard(packNamed("rare"), random));
    return cards;
  };
  CHECK(open() == open());
}

TEST_CASE("a box adds a shiny S of its set, and one card in fifty is shiny") {
  const PackRoller roller = originalRoller();
  Random random{Seed};
  const PackDef& pack = packNamed("ice");
  const PackedCard extra = roller.boxCard(pack, random);
  CHECK(extra.shiny);
  CHECK(extra.rarity == Rarity::S);
  CHECK(originalRules().setOf(extra.card) == pack.sets.front());
  PackCounters counters;
  std::int32_t shiny = 0;
  for (std::int32_t i = 0; i < 20'000; ++i) {
    shiny += static_cast<std::int32_t>(
        std::ranges::count_if(roller.open(pack, counters, random), &PackedCard::shiny));
  }
  CHECK(shiny == doctest::Approx(2000).epsilon(0.07));
}

TEST_CASE("a pack without pity leaves the counters of luck alone") {
  const PackRoller roller = originalRoller();
  Random random{Seed};
  PackCounters counters{.sinceS = 2, .sinceSs = 9};
  const auto cards = roller.open(packNamed("champion"), counters, random);
  CHECK(cards.back().rarity >= Rarity::S);
  CHECK(counters.sinceS == 2);
  CHECK(counters.sinceSs == 9);
}
