#pragma once

#include <BattleGround.hpp>

#include <cstdint>
#include <optional>

namespace battle_test {

using namespace dwe::game::battle;

// A ground seen from straight above: a screen pixel is eight world units, x right and z down, the
// lift up the screen. With walls on every side it blocks every step.
class TopDownGround final : public BattleGround {
public:
  enum class Walls : std::uint8_t { None, Everywhere };

  explicit TopDownGround(Walls walls = Walls::None) : walls_(walls) {}

  static constexpr std::int32_t UnitsPerPixel = 8;
  [[nodiscard]] std::optional<ScreenPoint> screenPointOf(Point ground,
                                                         std::int32_t height) const override {
    return ScreenPoint{.x = ground.x / UnitsPerPixel, .y = (ground.z - height) / UnitsPerPixel};
  }
  [[nodiscard]] bool blocksStep(Point /*from*/, Point /*to*/,
                                std::int32_t /*radius*/) const override {
    return walls_ == Walls::Everywhere;
  }

private:
  Walls walls_;
};

} // namespace battle_test
