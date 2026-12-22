#include <array>
#include <optional>

#include "Decisions.hpp"

namespace dwe::game::card_duel::ai {

namespace {

// The circle, triangle and cross attacks weigh 2, 3 and 5 in a weighted pick.
constexpr std::array<std::int32_t, AttackCount> AttackWeights{2, 3, 5};
constexpr std::uint8_t TotalsOff = 2;

std::int32_t countOutlook(const BattleForecast& forecast, Outlook outlook) {
  std::int32_t count = 0;
  for (const AttackForecast& attack : forecast) {
    count += attack.outlook == outlook ? 1 : 0;
  }
  return count;
}

std::uint8_t firstWith(const BattleForecast& forecast, Outlook outlook) {
  for (std::uint8_t i = 0; i < AttackCount; ++i) {
    if (forecast[i].outlook == outlook) {
      return i;
    }
  }
  return 0;
}

std::uint8_t weightedPick(const BattleForecast& forecast, Outlook outlook,
                          ruleset::Random& random) {
  std::int32_t weight = 0;
  for (std::size_t i = 0; i < AttackCount; ++i) {
    weight += forecast[i].outlook == outlook ? AttackWeights[i] : 0;
  }
  std::int32_t pick = random.below(weight);
  std::uint8_t last = 0;
  for (std::uint8_t i = 0; i < AttackCount; ++i) {
    if (forecast[i].outlook != outlook) {
      continue;
    }
    if (pick < AttackWeights[i]) {
      return i;
    }
    pick -= AttackWeights[i];
    last = i;
  }
  return last;
}

// The attacker keeps the most HP of its own, the defender leaves the foe the least; empty when
// two attacks tie on it.
std::optional<std::uint8_t> bestByTotals(const AiContext& ctx, const BattleForecast& forecast) {
  const bool attacker = ctx.state.turnPlayer == ctx.self;
  const auto total = [&](std::size_t i) {
    return attacker ? forecast[i].totalOwn : -forecast[i].totalFoe;
  };
  std::uint8_t best = 0;
  for (std::uint8_t i = 1; i < AttackCount; ++i) {
    if (total(best) < total(i)) {
      best = i;
    }
  }
  std::int32_t same = 0;
  for (std::size_t i = 0; i < AttackCount; ++i) {
    same += total(i) == total(best) ? 1 : 0;
  }
  return same >= 2 ? std::nullopt : std::optional<std::uint8_t>{best};
}

} // namespace

std::uint8_t chooseAttack(const AiContext& ctx, const BattleForecast& forecast) {
  const std::int32_t sure = countOutlook(forecast, Outlook::AlwaysWins);
  if (sure != 0) {
    return sure == 1 ? firstWith(forecast, Outlook::AlwaysWins)
                     : weightedPick(forecast, Outlook::AlwaysWins, ctx.random);
  }
  const std::int32_t safe = countOutlook(forecast, Outlook::Safe);
  if (safe == 1) {
    return firstWith(forecast, Outlook::Safe);
  }
  if (ctx.me().style.attack != TotalsOff && ctx.random.below(2) == 1) {
    if (const std::optional<std::uint8_t> best = bestByTotals(ctx, forecast)) {
      return *best;
    }
  }
  if (safe != 0) {
    return weightedPick(forecast, Outlook::Safe, ctx.random);
  }
  return static_cast<std::uint8_t>(ctx.random.below(static_cast<std::int32_t>(AttackCount)));
}

} // namespace dwe::game::card_duel::ai
