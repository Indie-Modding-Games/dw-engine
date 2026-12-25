#pragma once

#include <CoreMath.hpp>

#include <optional>
#include <span>
#include <vector>

namespace dwe::game::field {

class Field;
struct FigureOnMap;

// A place the ridden figure could go to.
struct RideMark {
  // In the original's x and z, and in world space.
  glm::ivec2 point{};
  glm::vec3 place{};
  // Whether a confirm takes it there.
  bool chosen = false;
};

// The places a ridden figure could go to now and the one its rider has chosen among them.
class RideMarks {
public:
  void clear() { marks_.clear(); }
  // Clears them, and forgets the chosen one and the direction held.
  void forget() { *this = {}; }
  // Looks for them again. The chosen one is kept, or else the one most ahead of the figure is.
  void find(const Field& field, const FigureOnMap& figure);
  [[nodiscard]] std::span<const RideMark> all() const { return marks_; }
  // The chosen one, or null without marks.
  [[nodiscard]] const RideMark* chosen() const;

  // A ground direction held for this long, or zero: a new press, or one held long enough to count
  // again, chooses the nearest mark that way from the chosen one.
  void steer(glm::vec2 heading, float seconds);
  // Chooses the mark within reach of a clicked place; whether it already was the chosen one.
  bool click(glm::vec3 place, float reach);

private:
  bool pressed(glm::vec2 heading, float seconds);
  void choose(const RideMark& mark);

  std::vector<RideMark> marks_;
  std::optional<glm::ivec2> kept_;
  glm::vec2 heading_{0.0F};
  float held_ = 0.0F;
};

} // namespace dwe::game::field
