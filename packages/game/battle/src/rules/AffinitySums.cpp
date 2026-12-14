#include <BattleRules.hpp>

#include <cstdint>
#include <optional>
#include <span>

namespace dwe::game::battle {

std::int32_t affinitySum(const AffinityRules& affinity, std::int32_t moveSpecial,
                         std::span<const std::optional<std::int32_t>> defenderSpecials) {
  std::int32_t sum = 0;
  for (const std::optional<std::int32_t>& special : defenderSpecials) {
    sum += special ? affinityOf(affinity, moveSpecial, *special) : affinity.emptySlot;
  }
  return sum;
}

std::int32_t advantageOf(std::int32_t sum, std::int32_t divisor) {
  constexpr std::int32_t Big = 2;
  if (divisor <= 0) {
    return 0;
  }
  if (sum * 3 >= divisor * 5) {
    return Big;
  }
  if (sum * 3 >= divisor * 4) {
    return 1;
  }
  if (sum * 2 < divisor) {
    return -Big;
  }
  if (sum * 5 <= divisor * 4) {
    return -1;
  }
  return 0;
}

} // namespace dwe::game::battle
