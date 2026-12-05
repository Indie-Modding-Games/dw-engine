#include <ShopJob.hpp>

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <numeric>

namespace dwe::game::shop_job {

namespace {

constexpr std::int64_t Percent = 100;

} // namespace

std::int32_t BudgetKnowledge::chance(Level level) const {
  const std::int64_t total = std::accumulate(weights_.begin(), weights_.end(), std::int64_t{0});
  if (total <= 0 || level < 0 || level >= NoSale) {
    return 0;
  }
  std::int64_t buys = 0;
  for (Level budget = 0; budget <= level; ++budget) {
    buys += weights_.at(static_cast<std::size_t>(budget));
  }
  // Rounded to the nearest percent.
  return static_cast<std::int32_t>(((buys * Percent) + (total / 2)) / total);
}

Reaction BudgetKnowledge::predicted(const ShopJobRules& rules, Level level) const {
  std::array<std::int64_t, Reactions> likely{};
  for (std::size_t budget = 0; budget < weights_.size(); ++budget) {
    const Reaction reaction = reactionTo(rules, level, static_cast<Level>(budget));
    likely.at(static_cast<std::size_t>(reaction)) += weights_.at(budget);
  }
  const auto most = std::ranges::max_element(likely);
  return static_cast<Reaction>(std::distance(likely.begin(), most));
}

void BudgetKnowledge::ruleOut(const ShopJobRules& rules, Level level, Reaction reaction) {
  for (std::size_t budget = 0; budget < weights_.size(); ++budget) {
    if (reactionTo(rules, level, static_cast<Level>(budget)) != reaction) {
      weights_.at(budget) = 0;
    }
  }
}

void BudgetKnowledge::shift(std::int32_t levels) {
  weights_ = shiftWeights(weights_, levels);
  moodShift_ += levels;
}

} // namespace dwe::game::shop_job
