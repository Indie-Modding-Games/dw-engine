#include <algorithm>
#include <array>
#include <span>
#include <utility>
#include <vector>

#include "Decisions.hpp"

namespace dwe::game::card_duel::ai {

namespace {

struct Candidate {
  CardRef card = NoCard;
  std::int32_t specialtyInHand = 0;
  std::int32_t armorInHand = 0;
  std::int32_t cost = 0;
  std::int32_t specialtyInDeck = 0;
  std::int32_t supports = 0;
};

using Candidates = std::vector<Candidate>;
using CandidateFilter = void (*)(Candidates&);

template <typename Keep>
void keepIf(Candidates& cands, Keep&& keep) {
  if (std::ranges::any_of(cands, keep)) {
    std::erase_if(cands, [&](const Candidate& c) { return !keep(c); });
  }
}

template <auto Field, bool Highest>
void keepBest(Candidates& cands) {
  const auto value = [](const Candidate& c) { return c.*Field; };
  const auto best = Highest ? std::ranges::max(cands, {}, value).*Field
                            : std::ranges::min(cands, {}, value).*Field;
  keepIf(cands, [&](const Candidate& c) { return c.*Field == best; });
}

void keepNoSupport(Candidates& cands) {
  keepIf(cands, [](const Candidate& c) { return c.supports == 0; });
}

void keepSpecialtyNotInHand(Candidates& cands) {
  keepIf(cands, [](const Candidate& c) { return c.specialtyInHand == 0; });
}

constexpr std::array<CandidateFilter, 3> FirstLevelFilters{
    keepBest<&Candidate::armorInHand, true>, keepBest<&Candidate::specialtyInDeck, true>,
    keepNoSupport};
constexpr std::array<CandidateFilter, 4> HighLevelFilters{
    keepBest<&Candidate::specialtyInDeck, false>, keepSpecialtyNotInHand, keepNoSupport,
    keepBest<&Candidate::cost, true>};

CardRef narrow(Candidates cands, std::span<const CandidateFilter> filters,
               ruleset::Random& random) {
  for (const CandidateFilter filter : filters) {
    if (cands.size() == 1) {
      break;
    }
    filter(cands);
  }
  if (cands.size() == 1) {
    return cands.front().card;
  }
  return cands[static_cast<std::size_t>(random.below(static_cast<std::int32_t>(cands.size())))]
      .card;
}

Candidates candidatesOfLevel(const PlayerState& self, std::int32_t level) {
  Candidates cands;
  for (const CardRef card : self.zones.hand.slots()) {
    const CreatureStats* stats = creatureAt(self, card);
    if (stats == nullptr || levelOf(*stats) != level) {
      continue;
    }
    const auto ofSpecialty = [&](const CreatureStats& s) {
      return s.specialty == stats->specialty;
    };
    cands.push_back({.card = card,
                     .specialtyInHand = countCreatures(self, self.zones.hand, ofSpecialty),
                     .armorInHand = countCreatures(self, self.zones.hand,
                                                   [&](const CreatureStats& s) {
                                                     return ofSpecialty(s) &&
                                                            levelOf(s) == ArmorLevel;
                                                   }),
                     .cost = stats->evolveCost,
                     .specialtyInDeck = countCreatures(self, self.zones.deck, ofSpecialty),
                     .supports = supportCount(self, card)});
  }
  return cands;
}

// The place style: 0 and 1 narrow the candidates down, 2 picks one at random, 3 leaves the choice
// to the duel (its first creature).
CardRef placeFromLevel(const AiContext& ctx, Candidates cands, std::int32_t level) {
  switch (ctx.me().style.place) {
  case 0:
  case 1:
    return narrow(std::move(cands),
                  level == 0 ? std::span<const CandidateFilter>{FirstLevelFilters}
                             : std::span<const CandidateFilter>{HighLevelFilters},
                  ctx.random);
  case 2:
    return narrow(std::move(cands), {}, ctx.random);
  default:
    return NoCard;
  }
}

} // namespace

CardRef choosePlace(const AiContext& ctx) {
  const PlayerState& self = ctx.me();
  for (const CardRef card : self.zones.hand.slots()) {
    if (creatureAt(self, card) != nullptr && self.isPartner(card)) {
      return card;
    }
  }
  for (std::int32_t level = 0; level < LevelCount; ++level) {
    Candidates cands = candidatesOfLevel(self, level);
    if (cands.size() == 1) {
      return cands.front().card;
    }
    if (cands.size() > 1 && level != ArmorLevel) {
      return placeFromLevel(ctx, std::move(cands), level);
    }
  }
  return NoCard;
}

} // namespace dwe::game::card_duel::ai
