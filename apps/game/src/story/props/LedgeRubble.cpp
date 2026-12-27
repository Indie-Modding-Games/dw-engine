#include "story/props/LedgeRubble.hpp"

#include <SessionStoryProps.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

namespace dwe::app {

void LedgeRubble::clear(float floor) {
  floor_ = floor;
  stones_.clear();
  dust_.clear();
}

std::vector<LedgeDust> LedgeRubble::takeDust() {
  return std::exchange(dust_, {});
}

void LedgeRubble::advance(float seconds) {
  for (LedgeStone& stone : stones_) {
    stone.speed.y -= session::LedgePull * seconds;
    stone.place += stone.speed * seconds;
    stone.turn += stone.spin * seconds;
  }
  std::erase_if(stones_, [this](const LedgeStone& stone) { return stone.place.y < floor_; });
}

void LedgeRubble::throwStones(std::span<const glm::vec3> from, int count, float up) {
  if (from.empty()) {
    return;
  }
  const std::size_t first = pick(from.size());
  for (int i = 0; i < count; ++i) {
    const glm::vec3 place = from[(first + static_cast<std::size_t>(i)) % from.size()];
    stones_.push_back(
        {.place = place + glm::vec3{roll(-60.0F, 60.0F), 10.0F, roll(-60.0F, 60.0F)},
         .speed = {roll(-260.0F, 160.0F), up * roll(0.5F, 1.0F), roll(-160.0F, 160.0F)},
         .turn = roll(0.0F, 6.0F),
         .spin = roll(-9.0F, 9.0F),
         .axis = glm::normalize(glm::vec3{roll(0.2F, 1.0F), roll(0.2F, 1.0F), roll(0.2F, 1.0F)}),
         .size = roll(12.0F, 34.0F)});
  }
}

void LedgeRubble::puff(glm::vec3 at, float spread, float size) {
  dust_.push_back(
      {.place = at + glm::vec3{roll(-spread, spread), 0.0F, roll(-spread, spread)}, .size = size});
}

std::size_t LedgeRubble::pick(std::size_t count) {
  return static_cast<std::size_t>(random_.below(static_cast<std::int32_t>(count)));
}

float LedgeRubble::roll(float low, float high) {
  constexpr std::int32_t Steps = 1000;
  return low + ((high - low) * static_cast<float>(random_.below(Steps)) / Steps);
}

} // namespace dwe::app
