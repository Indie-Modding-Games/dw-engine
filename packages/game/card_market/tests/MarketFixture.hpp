#pragma once

#include <CardMarketPacks.hpp>
#include <CardMarketRules.hpp>
#include <CoreYaml.hpp>
#include <Ruleset.hpp>

#include <doctest/doctest.h>

#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <string_view>

namespace dwe::game::card_market::testing {

inline core::Result<CardMarketRules> readRules(std::string_view yaml) {
  auto node = core::parseYaml(yaml);
  if (!node) {
    return std::unexpected{node.error()};
  }
  return parseCardMarketRules(ruleset::Section{
      .name = "card_market", .owner = "test", .file = "card_market.yaml", .node = *node});
}

// The game pack's own packs, shops and steps.
inline const CardMarketRules& originalRules() {
  static const CardMarketRules rules = [] {
    std::ifstream file{std::string{DWE_ORIGINAL_RULES} + "/card_market.yaml"};
    const std::string yaml{std::istreambuf_iterator<char>{file}, {}};
    auto read = readRules(yaml);
    REQUIRE_MESSAGE(read.has_value(), (read ? std::string{} : read.error().message));
    return read.value_or(CardMarketRules{});
  }();
  return rules;
}

// The cards of the sets below a number stand in for the card pack's creatures.
inline constexpr CardId FirstOption = 191;

inline std::set<CardId> creatures() {
  std::set<CardId> ids;
  for (CardId card = 0; card < FirstOption; ++card) {
    ids.insert(card);
  }
  return ids;
}

inline PackRoller originalRoller() {
  return PackRoller{&originalRules(), creatures()};
}

inline const PackDef& packNamed(std::string_view id) {
  const auto number = originalRules().packNumber(id);
  REQUIRE(number.has_value());
  return originalRules().packs.at(number.value_or(0));
}

inline const PackRoll& standardRoll() {
  return originalRules().rolls.front();
}

} // namespace dwe::game::card_market::testing
