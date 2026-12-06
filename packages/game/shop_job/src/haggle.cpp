#include <ShopJob.hpp>

#include <algorithm>

namespace dwe::game::shop_job {

Haggle::Haggle(const ShopJobRules& rules, const Customer& customer)
    : rules_{&rules}, customer_{customer}, known_{budgetWeights(rules.species.at(customer.species)),
                                                  rules.moods.at(customer.mood).shift},
      patience_{rules.species.at(customer.species).patience} {}

bool Haggle::canTalk() const {
  return !over_ && !talked_ && patience_ >= rules_->talkNeeds;
}

std::int32_t Haggle::chance(Level level) const {
  return known_.chance(level);
}

Reaction Haggle::predicted(Level level) const {
  return known_.predicted(*rules_, level);
}

OfferResult Haggle::offer(Level level) {
  if (over_ || level < 0 || level >= NoSale) {
    return {.reaction = Reaction::Pleased, .sold = false, .profit = 0, .leaves = false};
  }
  const Reaction reaction = reactionTo(*rules_, level, customer_.budget);
  offers_.push_back({.level = level, .reaction = reaction});
  if (level >= customer_.budget) {
    over_ = true;
    return {.reaction = reaction,
            .sold = true,
            .profit = rules_->profit(customer_.item, level),
            .leaves = false};
  }
  known_.ruleOut(*rules_, level, reaction);
  patience_ = std::max(0, patience_ - rules_->rulesOf(reaction).patienceCost);
  over_ = patience_ == 0;
  return {.reaction = reaction, .sold = false, .profit = 0, .leaves = over_};
}

bool Haggle::talk() {
  if (!canTalk()) {
    return false;
  }
  talked_ = true;
  patience_ -= rules_->talkCost;
  customer_.budget = shiftBudget(customer_.budget, rules_->talkShift);
  known_.shift(rules_->talkShift);
  return true;
}

void Haggle::dismiss() {
  over_ = true;
}

} // namespace dwe::game::shop_job
