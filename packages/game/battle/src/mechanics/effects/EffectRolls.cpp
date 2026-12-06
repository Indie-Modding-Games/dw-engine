#include "mechanics/effects/EffectRolls.hpp"

#include <cstdint>
#include <utility>

namespace dwe::game::battle {

namespace {

// rand() of the original's C library.
constexpr std::uint32_t RandRange = 0x8000;

} // namespace

std::uint32_t EffectRolls::draw() {
  if (battle_ != nullptr) {
    return battle_->next() % RandRange;
  }
  return own_() % RandRange;
}

std::int32_t EffectRolls::inRange(std::int32_t min, std::int32_t max) {
  if (max == min) {
    return min;
  }
  if (max < min) {
    std::swap(min, max);
  }
  const auto span = static_cast<std::uint64_t>(static_cast<std::int64_t>(max) - min) + 1;
  return static_cast<std::int32_t>(min + static_cast<std::int64_t>(own_() % span));
}

} // namespace dwe::game::battle
