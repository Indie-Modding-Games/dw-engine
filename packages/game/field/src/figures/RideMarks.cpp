#include <Field.hpp>
#include <FigurePushes.hpp>
#include <Figures.hpp>
#include <RideMarks.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

#include "figures/FigureCells.hpp"
#include "motion/GroundMath.hpp"

namespace dwe::game::field {

namespace {

// A direction held this long counts as pressed again.
constexpr float RepeatSeconds = 0.35F;
// Turning the stick by more than a sixth of a turn is a new press.
constexpr float SamePress = 0.5F;
// How far to the side a mark may be, and what that costs it against one straight that way.
constexpr float LeastTowardsMark = 0.5F;
constexpr float AsideCost = 2.0F;

} // namespace

void RideMarks::find(const Field& field, const FigureOnMap& figure) {
  marks_.clear();
  for (const glm::ivec2 step : figure.figure.ride->steps) {
    const glm::ivec2 point = figure.point() + step;
    if (field.stage().pushes().canLand({.figure = figure.key, .point = point})) {
      marks_.push_back({.point = point, .place = worldAt(figure, point)});
    }
  }
  if (marks_.empty()) {
    return;
  }
  const auto kept = std::ranges::find_if(
      marks_, [this](const RideMark& mark) { return kept_ && mark.point == *kept_; });
  const glm::vec2 ahead =
      ground(assets::forwardOfYaw(assets::yawFromOriginal(figure.figure.rotation)));
  choose(kept != marks_.end()
             ? *kept
             : *std::ranges::max_element(marks_, {}, [&](const RideMark& mark) {
                 return glm::dot(ahead, glm::normalize(ground(mark.place - figure.position)));
               }));
}

const RideMark* RideMarks::chosen() const {
  const auto found = std::ranges::find_if(marks_, &RideMark::chosen);
  return found != marks_.end() ? &*found : nullptr;
}

void RideMarks::choose(const RideMark& mark) {
  kept_ = mark.point;
  for (RideMark& each : marks_) {
    each.chosen = each.point == *kept_;
  }
}

bool RideMarks::pressed(glm::vec2 heading, float seconds) {
  if (heading == glm::vec2{0.0F}) {
    heading_ = heading;
    return false;
  }
  const glm::vec2 now = glm::normalize(heading);
  held_ += seconds;
  if (glm::dot(heading_, now) >= SamePress && held_ < RepeatSeconds) {
    return false;
  }
  heading_ = now;
  held_ = 0.0F;
  return true;
}

void RideMarks::steer(glm::vec2 heading, float seconds) {
  const RideMark* from = chosen();
  if (!pressed(heading, seconds) || from == nullptr) {
    return;
  }
  const RideMark* best = nullptr;
  float least = std::numeric_limits<float>::max();
  for (const RideMark& mark : marks_) {
    const glm::vec2 way = ground(mark.place - from->place);
    const float along = glm::dot(way, heading_);
    const float aside = std::abs((way.x * heading_.y) - (way.y * heading_.x));
    const float cost = along + (AsideCost * aside);
    if (along > 0.0F && along >= aside * LeastTowardsMark && cost < least) {
      least = cost;
      best = &mark;
    }
  }
  if (best != nullptr) {
    choose(*best);
  }
}

bool RideMarks::click(glm::vec3 place, float reach) {
  const auto nearest = std::ranges::min_element(
      marks_, {}, [&](const RideMark& mark) { return groundDistance(mark.place, place); });
  if (nearest == marks_.end() || groundDistance(nearest->place, place) > reach) {
    return false;
  }
  const bool again = nearest->chosen;
  choose(*nearest);
  return again;
}

} // namespace dwe::game::field
