#include <CardMarketPacks.hpp>

#include <algorithm>
#include <numeric>

namespace dwe::game::card_market {

namespace {

constexpr std::int32_t Percent = 100;

Rarity rollRarity(const PerRarity& odds, ruleset::Random& random) {
  std::int32_t roll = random.below(Percent);
  for (std::size_t rarity = 0; rarity < Rarities; ++rarity) {
    roll -= odds.at(rarity);
    if (roll < 0) {
      return static_cast<Rarity>(rarity);
    }
  }
  return Rarity::Ss;
}

template <class Items>
const auto& pick(const Items& items, ruleset::Random& random) {
  return items.at(static_cast<std::size_t>(random.below(static_cast<std::int32_t>(items.size()))));
}

double share(std::int32_t percent) {
  return static_cast<double>(percent) / Percent;
}

} // namespace

std::int32_t ssChance(const PackRoll& roll, std::int32_t pack) {
  if (!roll.pity) {
    return roll.lastSs;
  }
  if (pack >= roll.pity->ssSureAt) {
    return Percent;
  }
  const std::int32_t raised = std::max(0, pack - roll.pity->ssRisesFrom + 1) * roll.pity->ssStep;
  return std::min(Percent, roll.lastSs + raised);
}

PerRarity lastCardOdds(const PackRoll& roll, const PackCounters& counters) {
  const std::int32_t ss = ssChance(roll, counters.sinceSs + 1);
  const bool sure = roll.pity && counters.sinceS + 1 >= roll.pity->sWithin;
  const std::int32_t s = sure ? Percent - ss : std::min(roll.lastS, Percent - ss);
  return {0, Percent - ss - s, s, ss};
}

std::int32_t packsToSureS(const PackRoll& roll, const PackCounters& counters) {
  return roll.pity ? std::max(1, roll.pity->sWithin - counters.sinceS) : 0;
}

std::int32_t packsToSureSs(const PackRoll& roll, const PackCounters& counters) {
  return roll.pity ? std::max(1, roll.pity->ssSureAt - counters.sinceSs) : 0;
}

// Each SS starts both counters again, so one stretch between two SS stands for all of them:
// `state[k]` is how likely it is to be there still, k packs after the last S.
LongRunOdds longRunOdds(const PackRoll& roll) {
  LongRunOdds odds;
  const std::int32_t longest = roll.pity ? roll.pity->ssSureAt : 1;
  const std::int32_t within = roll.pity ? roll.pity->sWithin : 1;
  std::vector<double> state(static_cast<std::size_t>(within), 0.0);
  state.front() = 1;
  std::array<double, Rarities> last{};
  double packs = 0;
  for (std::int32_t pack = 0; pack < longest; ++pack) {
    std::vector<double> next(state.size(), 0.0);
    for (std::size_t since = 0; since < state.size(); ++since) {
      const PerRarity chances =
          lastCardOdds(roll, {.sinceS = static_cast<std::int32_t>(since), .sinceSs = pack});
      packs += state[since];
      for (std::size_t rarity = 0; rarity < Rarities; ++rarity) {
        last.at(rarity) += state[since] * share(chances.at(rarity));
      }
      next.front() += state[since] * share(chances.at(indexOf(Rarity::S)));
      if (since + 1 < next.size()) {
        next[since + 1] += state[since] * share(chances.at(indexOf(Rarity::R)));
      }
    }
    state = std::move(next);
  }
  const double cards = roll.size();
  for (std::size_t rarity = 0; rarity < Rarities; ++rarity) {
    odds.best.at(rarity) = Percent * last.at(rarity) / packs;
    const double plain = std::accumulate(roll.slots.begin(), roll.slots.end(), 0.0,
                                         [rarity](double sum, const PackSlot& slot) {
                                           return sum + (slot.count * share(slot.odds.at(rarity)));
                                         });
    odds.cards.at(rarity) = Percent * (plain + (last.at(rarity) / packs)) / cards;
  }
  odds.packsPerSs = last.at(indexOf(Rarity::Ss)) > 0 ? packs / last.at(indexOf(Rarity::Ss)) : 0;
  return odds;
}

PackedCard PackRoller::draw(const PackDef& pack, Rarity rarity, bool creature,
                            ruleset::Random& random) const {
  const std::size_t set = pack.sets.size() == 1 ? pack.sets.front() : pick(pack.sets, random);
  const std::vector<CardId>& all = rules_->sets.at(set).of(rarity);
  if (creature) {
    std::vector<CardId> some;
    std::ranges::copy_if(all, std::back_inserter(some),
                         [this](CardId card) { return creatures_.contains(card); });
    if (!some.empty()) {
      return {.card = pick(some, random), .rarity = rarity};
    }
  }
  return {.card = pick(all, random), .rarity = rarity};
}

std::optional<CardId> PackRoller::featured(std::size_t set, const PackCounters& counters) const {
  const std::vector<CardId>& cards = rules_->sets.at(set).of(Rarity::Ss);
  if (cards.empty()) {
    return std::nullopt;
  }
  return cards.at(static_cast<std::size_t>(counters.featured) % cards.size());
}

PackedCard PackRoller::drawSs(const PackDef& pack, const PackRoll& roll, PackCounters& counters,
                              ruleset::Random& random) const {
  const std::optional<CardId> wanted =
      roll.pity ? featured(pack.sets.front(), counters) : std::nullopt;
  if (!wanted) {
    return draw(pack, Rarity::Ss, false, random);
  }
  std::vector<CardId> others = rules_->sets.at(pack.sets.front()).of(Rarity::Ss);
  std::erase(others, *wanted);
  if (counters.featuredSure || random.chance(roll.pity->featured) || others.empty()) {
    counters.featuredSure = false;
    counters.featured = (counters.featured + 1) % static_cast<std::int32_t>(others.size() + 1);
    return {.card = *wanted, .rarity = Rarity::Ss, .shiny = false, .featured = true};
  }
  counters.featuredSure = true;
  return {.card = pick(others, random), .rarity = Rarity::Ss};
}

std::vector<PackedCard> PackRoller::open(const PackDef& pack, PackCounters& counters,
                                         ruleset::Random& random) const {
  const PackRoll& roll = rules_->rolls.at(pack.roll);
  std::vector<PackedCard> cards;
  for (const PackSlot& slot : roll.slots) {
    for (std::int32_t i = 0; i < slot.count; ++i) {
      cards.push_back(draw(pack, rollRarity(slot.odds, random), slot.creature, random));
    }
  }
  const Rarity best = rollRarity(lastCardOdds(roll, counters), random);
  cards.push_back(best == Rarity::Ss ? drawSs(pack, roll, counters, random)
                                     : draw(pack, best, best == Rarity::R, random));
  if (roll.pity) {
    counters.sinceS = best >= Rarity::S ? 0 : counters.sinceS + 1;
    counters.sinceSs = best == Rarity::Ss ? 0 : counters.sinceSs + 1;
  }
  ++counters.opened;
  for (PackedCard& card : cards) {
    card.shiny = roll.shinyOneIn > 0 && random.below(roll.shinyOneIn) == 0;
  }
  return cards;
}

PackedCard PackRoller::boxCard(const PackDef& pack, ruleset::Random& random) const {
  PackedCard card = draw(pack, Rarity::S, false, random);
  card.shiny = true;
  return card;
}

} // namespace dwe::game::card_market
