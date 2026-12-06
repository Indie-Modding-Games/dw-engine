#pragma once

#include <RulesetRandom.hpp>

#include <cstdint>
#include <random>

namespace dwe::game::battle {

// The effects' random numbers: the scripts' rand() draws come from the battle's rolls once it gives
// them (EffectRunner::useRolls), else from the runner's own sequence, which also answers rng.c:
// customRandom (it is not the battle's rand()).
class EffectRolls {
public:
  explicit EffectRolls(std::uint32_t seed) : own_(seed) {}

  void use(ruleset::Random* battle) { battle_ = battle; }
  [[nodiscard]] ruleset::Random* battle() const { return battle_; }
  // One draw of the original's rand(): 0 to 0x7FFF.
  std::uint32_t draw();
  // rng.c: customRandom: a value from min to max, both included.
  std::int32_t inRange(std::int32_t min, std::int32_t max);

private:
  std::minstd_rand own_;
  ruleset::Random* battle_ = nullptr;
};

} // namespace dwe::game::battle
