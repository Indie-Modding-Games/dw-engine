#include <CardMarketRules.hpp>

#include <doctest/doctest.h>

#include "card_market/CollectorText.hpp"

TEST_CASE("a collector's line names the cards of its rules") {
  dwe::game::card_market::CardMarketRules rules;
  rules.collectors.push_back({.id = 7, .takes = {154, 3}, .card = 150});
  rules.collectors.push_back({.id = 8, .takes = {18}, .bits = 100, .card = {}});
  using dwe::app::collectorCard;
  CHECK(collectorCard(rules, "collector_takes:7") == 154);
  CHECK(collectorCard(rules, "collector_gives:7") == 150);
  CHECK(collectorCard(rules, "collector_takes:8") == 18);
  for (const char* other : {"collector_gives:8", "collector_takes:9",
                            "collector_takes:", "collector_takes:7x", "partner"}) {
    CAPTURE(other);
    CHECK_FALSE(collectorCard(rules, other).has_value());
  }
  CHECK(dwe::app::duelCardNameKey(18) == "duel_cards.card_name.0018");
}
