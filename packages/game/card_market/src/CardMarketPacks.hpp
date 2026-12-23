#pragma once

#include <CardMarketRules.hpp>
#include <RulesetRandom.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <set>
#include <vector>

// Rolling a pack and saying its odds. Both read the same numbers, so what the menu shows is what
// the pack does.
namespace dwe::game::card_market {

// What a set's packs remember; they never expire.
struct PackCounters {
  // The packs opened since the last S or better, and since the last SS.
  std::int32_t sinceS = 0;
  std::int32_t sinceSs = 0;
  // Which of the set's SS is the featured one; it changes once it comes out.
  std::int32_t featured = 0;
  // The next SS is the featured one.
  bool featuredSure = false;
  // The packs opened in all.
  std::int32_t opened = 0;

  bool operator==(const PackCounters&) const = default;
};

struct PackedCard {
  CardId card = 0;
  Rarity rarity = Rarity::C;
  bool shiny = false;
  bool featured = false;

  bool operator==(const PackedCard&) const = default;
};

// The odds of the next pack's last card, in percent by rarity.
[[nodiscard]] PerRarity lastCardOdds(const PackRoll& roll, const PackCounters& counters);

// How likely an SS is in the n-th pack since the last one (from 1).
[[nodiscard]] std::int32_t ssChance(const PackRoll& roll, std::int32_t pack);

// In how many packs an S or better, and an SS, are sure (1: the next one); 0 without pity.
[[nodiscard]] std::int32_t packsToSureS(const PackRoll& roll, const PackCounters& counters);
[[nodiscard]] std::int32_t packsToSureSs(const PackRoll& roll, const PackCounters& counters);

// What many packs give, worked out from the roll and its pity: the best card of a pack and all of
// the cards by rarity, in percent, and the packs between two SS.
struct LongRunOdds {
  std::array<double, Rarities> best{};
  std::array<double, Rarities> cards{};
  double packsPerSs = 0;
};
[[nodiscard]] LongRunOdds longRunOdds(const PackRoll& roll);

// Rolls packs from the rules; `creatures` are the cards a creature-only slot can give.
class PackRoller {
public:
  PackRoller(const CardMarketRules* rules, std::set<CardId> creatures)
      : rules_{rules}, creatures_{std::move(creatures)} {}

  // A pack's cards, the last one last. `counters` are those of the pack's set, and move only for a
  // pack with pity.
  [[nodiscard]] std::vector<PackedCard> open(const PackDef& pack, PackCounters& counters,
                                             ruleset::Random& random) const;
  // The card a box adds: a shiny S of the pack's set.
  [[nodiscard]] PackedCard boxCard(const PackDef& pack, ruleset::Random& random) const;
  // The featured SS of a set; nothing for a set without SS.
  [[nodiscard]] std::optional<CardId> featured(std::size_t set, const PackCounters& counters) const;

private:
  [[nodiscard]] PackedCard draw(const PackDef& pack, Rarity rarity, bool creature,
                                ruleset::Random& random) const;
  [[nodiscard]] PackedCard drawSs(const PackDef& pack, const PackRoll& roll, PackCounters& counters,
                                  ruleset::Random& random) const;

  const CardMarketRules* rules_;
  std::set<CardId> creatures_;
};

} // namespace dwe::game::card_market
