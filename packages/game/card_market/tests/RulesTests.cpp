#include <CardMarketAlbum.hpp>
#include <CardMarketRules.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include "MarketFixture.hpp"

using namespace dwe::game::card_market;
using namespace dwe::game::card_market::testing;

namespace {

OwnedCards wholeSet(std::size_t set, std::uint8_t copies = 1) {
  OwnedCards owned;
  for (const auto& ids : originalRules().sets.at(set).cards) {
    for (const CardId card : ids) {
      owned[card] = copies;
    }
  }
  return owned;
}

const AlbumStep& stepNamed(std::string_view id) {
  const auto& album = originalRules().album;
  const auto found = std::ranges::find(album, id, &AlbumStep::id);
  REQUIRE(found != album.end());
  return *found;
}

std::string problemOf(std::string_view yaml) {
  const auto read = readRules(yaml);
  return read ? std::string{} : read.error().message;
}

constexpr std::string_view Tail = R"(
spares: {keep: 4, bits: {c: 5}, points: {c: 1}}
exchange: {c: 8}
history: 10
album: []
)";

} // namespace

TEST_CASE("the original rules hold 301 cards in six sets") {
  const CardMarketRules& rules = originalRules();
  CHECK(rules.cardCount() == 301);
  REQUIRE(rules.sets.size() == 6);
  for (std::size_t set = 0; set < 5; ++set) {
    CHECK(rules.sets.at(set).of(Rarity::C).size() == 26);
    CHECK(rules.sets.at(set).of(Rarity::R).size() == 15);
    CHECK(rules.sets.at(set).of(Rarity::S).size() == 8);
    CHECK(rules.sets.at(set).of(Rarity::Ss).size() == 3);
  }
  CHECK(rules.sets.back().size() == 41);
}

TEST_CASE("each shop sells its packs at its own price") {
  const CardMarketRules& rules = originalRules();
  const ShopDef* main = rules.shop(0);
  REQUIRE(main != nullptr);
  CHECK(rules.shopAt(main->map) == main);
  CHECK(main->packs.size() == rules.packs.size());
  CHECK(main->packs.front().price == 300);
  CHECK(main->packs.front().box->price == 2700);
  const ShopDef* specialist = rules.shop(2);
  REQUIRE(specialist != nullptr);
  REQUIRE(specialist->packs.size() == 1);
  CHECK(specialist->packs.front().price == 270);
  CHECK(specialist->packs.front().box->price == 2430);
  const ShopDef* exchange = rules.shop(6);
  REQUIRE(exchange != nullptr);
  CHECK(exchange->exchange);
  CHECK_FALSE(main->exchange);
  CHECK(std::ranges::all_of(rules.sets, &CardSet::exchanged));
  CHECK(rules.shop(99) == nullptr);
  CHECK(rules.shopAt("") == nullptr);
}

TEST_CASE("the steps of the collection count different cards") {
  const CardMarketRules& rules = originalRules();
  const OwnedCards owned = wholeSet(1, 3);
  CHECK(setProgress(rules.sets.at(1), owned) == Progress{.owned = 52, .total = 52});
  CHECK(albumProgress(rules, owned) == Progress{.owned = 52, .total = 301});
  CHECK(stepProgress(rules, stepNamed("ice"), owned).done());
  CHECK_FALSE(stepProgress(rules, stepNamed("fire"), owned).done());
  CHECK(stepProgress(rules, stepNamed("quarter"), owned) == Progress{.owned = 52, .total = 76});
}

TEST_CASE("a card's place in its set follows the album, the best rarity first") {
  const CardSet& set = originalRules().sets.at(1);
  std::int32_t place = 0;
  for (const Rarity rarity : {Rarity::Ss, Rarity::S, Rarity::R, Rarity::C}) {
    for (const CardId card : set.of(rarity)) {
      CHECK(placeIn(set, card) == ++place);
    }
  }
  CHECK(place == 52);
  CHECK(placeIn(originalRules().sets.at(0), set.of(Rarity::C).front()) == 0);
}

TEST_CASE("a whole set gives packs of the set with the most cards missing") {
  OwnedCards owned = wholeSet(0);
  owned.merge(wholeSet(1));
  CHECK(prizePack(originalRules(), stepNamed("fire"), owned) ==
        originalRules().packNumber("nature"));
  CHECK(prizePack(originalRules(), stepNamed("quarter"), owned) ==
        originalRules().packNumber("champion"));
  CHECK_FALSE(prizePack(originalRules(), stepNamed("half"), owned).has_value());
}

TEST_CASE("only the copies past four are spares") {
  const CardId common = originalRules().sets.front().of(Rarity::C).front();
  const CardId ultra = originalRules().sets.front().of(Rarity::Ss).front();
  const OwnedCards owned{{common, std::uint8_t{4}}, {ultra, std::uint8_t{6}}};
  CHECK(spareCopies(originalRules(), owned) ==
        std::vector{SpareCopies{.card = ultra, .rarity = Rarity::Ss, .count = 2}});
}

TEST_CASE("rules that cannot work are refused with the reason") {
  const std::string sets = "sets:\n- {id: a, cards: {c: [1], r: [2], s: [3], ss: []}}\n";
  const std::string noSs = sets +
                           "rolls: [{id: x, slots: [], last: {s: 10, ss: 5}, shiny_one_in: 0}]\n"
                           "packs: [{id: a, sets: [a], roll: x}]\nshops: []" +
                           std::string{Tail};
  CHECK(problemOf(noSs).contains("no card of rarity 'ss'"));
  const std::string badOdds =
      sets +
      "rolls: [{id: x, slots: [{count: 1, odds: {c: 90}}], last: {s: 0, ss: 0}, "
      "shiny_one_in: 0}]\npacks: []\nshops: []" +
      std::string{Tail};
  CHECK(problemOf(badOdds).contains("add up to 100"));
  const std::string twice = "sets:\n- {id: a, cards: {c: [1], r: [1], s: [], ss: []}}\n"
                            "rolls: []\npacks: []\nshops: []" +
                            std::string{Tail};
  CHECK(problemOf(twice).contains("two places"));
  const std::string unknown = sets +
                              "rolls: []\npacks: []\n"
                              "shops: [{id: 1, packs: [{pack: zzz}]}]" +
                              std::string{Tail};
  CHECK(problemOf(unknown).contains("'zzz'"));
}

TEST_CASE("the collectors take cards of the sets, and pay bits or give a card") {
  const CardMarketRules& rules = originalRules();
  const CollectorDef* buyer = rules.collector(121);
  REQUIRE(buyer != nullptr);
  CHECK(buyer->takes == std::vector<CardId>{18});
  CHECK(buyer->bits == 1500);
  CHECK(buyer->days == 1);
  CHECK_FALSE(buyer->card.has_value());
  const CollectorDef* swapper = rules.collector(159);
  REQUIRE(swapper != nullptr);
  CHECK(swapper->card == CardId{150});
  CHECK(swapper->days == 0);
  CHECK(rules.collector(1) == nullptr);

  const std::string base = "sets:\n- {id: a, cards: {c: [1], r: [2], s: [], ss: []}}\n"
                           "rolls: []\npacks: []\nshops: []" +
                           std::string{Tail};
  CHECK(problemOf(base).empty());
  const auto refused = [&base](std::string_view collectors) {
    return problemOf(base + "collectors: [" + std::string{collectors} + "]\n");
  };
  CHECK(refused("{id: 1, takes: [1], card: 2}").empty());
  CHECK(refused("{id: 1, takes: []}").contains("one card or more"));
  CHECK(refused("{id: 1, takes: [9]}").contains("in no set"));
  CHECK(refused("{id: 1, takes: [1, 1]}").contains("twice"));
  CHECK(refused("{id: 1, takes: [1], bits: 5, card: 2}").contains("not both"));
  CHECK_FALSE(refused("{id: 1, takes: [1]}, {id: 1, takes: [2]}").empty());
}
