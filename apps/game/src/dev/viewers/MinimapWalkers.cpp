#include "MinimapWalkers.hpp"

#include <array>

namespace dwe::app {

MinimapWalkers::MinimapWalkers(const assets::MapDocument& map) : map_{&map} {
  if (const assets::MapWarp* warp = map.warp(0); warp != nullptr) {
    const glm::vec3 spawn = assets::warpSpawn(*warp).position;
    position_ = {spawn.x, spawn.z};
  }
  if (blocked(position_)) {
    position_ = firstFreeCell();
  }
  trail_ = {position_};
}

void MinimapWalkers::tick(double seconds) {
  constexpr float Speed = 250.0F;
  constexpr double TurnEvery = 4.0;
  constexpr std::size_t PartnerDelay = 40;
  sinceTurn_ += seconds;
  const glm::vec2 step = direction() * (Speed * static_cast<float>(seconds));
  if (sinceTurn_ > TurnEvery ||
      blocked(position_ + (direction() * assets::CollisionCellSize * 0.5F))) {
    turn();
    sinceTurn_ = 0.0;
  } else {
    position_ += step;
  }
  trail_.push_back(position_);
  if (trail_.size() > PartnerDelay) {
    trail_.pop_front();
  }
}

ui::MinimapMarker MinimapWalkers::player() const {
  const glm::vec2 facing = direction();
  return {.x = position_.x, .z = position_.y, .facingX = facing.x, .facingZ = facing.y};
}

ui::MinimapMarker MinimapWalkers::partner() const {
  const glm::vec2 at = trail_.front();
  const glm::vec2 toward = trail_.size() > 1 ? trail_[1] - at : glm::vec2{0.0F, -1.0F};
  return {.x = at.x, .z = at.y, .facingX = toward.x, .facingZ = toward.y};
}

glm::vec2 MinimapWalkers::direction() const {
  constexpr std::array<glm::vec2, 4> Directions{glm::vec2{0.0F, -1.0F}, glm::vec2{1.0F, 0.0F},
                                                glm::vec2{0.0F, 1.0F}, glm::vec2{-1.0F, 0.0F}};
  return Directions.at(heading_);
}

void MinimapWalkers::turn() {
  constexpr std::array<std::size_t, 3> Turns{1, 3, 2};
  for (const std::size_t turn : Turns) {
    const std::size_t heading = (heading_ + turn) % 4;
    const std::size_t saved = heading_;
    heading_ = heading;
    if (!blocked(position_ + (direction() * assets::CollisionCellSize * 0.5F))) {
      return;
    }
    heading_ = saved;
  }
}

bool MinimapWalkers::blocked(glm::vec2 at) const {
  return map_->collision.isBlocked(assets::collisionCellAt({at.x, 0.0F, at.y}));
}

glm::vec2 MinimapWalkers::firstFreeCell() const {
  for (int row = 0; row < assets::MapCollision::Size; ++row) {
    for (int column = 0; column < assets::MapCollision::Size; ++column) {
      const assets::CollisionCell cell{.column = column, .row = row};
      if (!map_->collision.isBlocked(cell)) {
        const glm::vec3 center = assets::collisionCellCenter(cell);
        return {center.x, center.z};
      }
    }
  }
  return {0.0F, 0.0F};
}

} // namespace dwe::app
