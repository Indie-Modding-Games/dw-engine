#include <WorldChartCamera.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace dwe::game::world_chart {

namespace {

// What is left after one 60 Hz frame: of the way to the wanted zoom, of a throw's speed and of the
// way back from beyond an edge.
constexpr float FrameSeconds = 0.016F;
constexpr float ZoomLeft = 0.86F;
constexpr float SpeedLeft = 0.935F;
constexpr float EdgeLeft = 0.82F;
constexpr float DragBeyondEdge = 0.4F;
constexpr float NewestSpeed = 0.35F;
constexpr float ZoomDone = 0.0008F;
constexpr float StillSpeed = 0.01F;

float partLeft(float perFrame, float seconds) {
  return std::pow(perFrame, seconds / FrameSeconds);
}

float eased(float part) {
  return part < 0.5F ? 4.0F * part * part * part
                     : 1.0F - (std::pow((-2.0F * part) + 2.0F, 3.0F) / 2.0F);
}

} // namespace

Camera::Camera(const Frame& frame) : view_{.frame = frame} {
  flyTo(frame.home().centre(), frame.homeScale(), 0.0F);
}

void Camera::resize(const Screen& screen) {
  const float before = view_.frame.homeScale();
  view_.frame = view_.frame.on(screen);
  if (view_.frame.homeScale() != before) {
    flyTo(view_.centre, view_.scale * view_.frame.homeScale() / before, 0.0F);
  }
}

bool Camera::moving() const {
  return flight_ || motion_.held || motion_.pushing ||
         std::abs((motion_.wantedScale / view_.scale) - 1.0F) > ZoomDone ||
         glm::length(motion_.speed) > StillSpeed;
}

void Camera::zoomAt(float factor, glm::vec2 point) {
  flight_.reset();
  motion_.anchor = point;
  motion_.wantedScale =
      std::clamp(motion_.wantedScale * factor, view_.frame.leastScale(), view_.frame.mostScale());
}

void Camera::grab() {
  flight_.reset();
  motion_.held = true;
  motion_.wantedScale = view_.scale;
  motion_.speed = glm::vec2{0.0F};
}

void Camera::drag(glm::vec2 pixels, float seconds) {
  const Box box = view_.frame.limits(view_.scale);
  glm::vec2 moved = -pixels / view_.scale;
  const glm::vec2 speed = moved / std::max(seconds, 0.001F);
  for (int axis = 0; axis < 2; ++axis) {
    if (view_.centre[axis] < box.min[axis] || view_.centre[axis] > box.max[axis]) {
      moved[axis] *= DragBeyondEdge;
    }
  }
  view_.centre += moved;
  motion_.speed = glm::mix(motion_.speed, speed, NewestSpeed);
}

void Camera::release(bool thrown) {
  motion_.held = false;
  if (!thrown) {
    motion_.speed = glm::vec2{0.0F};
  }
}

void Camera::pinch(glm::vec2 from, glm::vec2 to, float factor) {
  flight_.reset();
  const glm::vec2 under = view_.toChart(from);
  view_.scale = motion_.wantedScale =
      std::clamp(view_.scale * factor, view_.frame.leastScale(), view_.frame.mostScale());
  view_.centre += under - view_.toChart(to);
}

void Camera::pan(glm::vec2 pixels) {
  flight_.reset();
  view_.centre += pixels / view_.scale;
  motion_.pushed = true;
}

void Camera::flyTo(glm::vec2 centre, float scale, float seconds) {
  const float to = std::clamp(scale, view_.frame.leastScale(), view_.frame.mostScale());
  const Box box = view_.frame.limits(to);
  motion_.held = false;
  motion_.speed = glm::vec2{0.0F};
  flight_ = Flight{.fromCentre = view_.centre,
                   .fromScale = view_.scale,
                   .toCentre = glm::clamp(centre, box.min, box.max),
                   .toScale = to,
                   .seconds = seconds};
  if (seconds <= 0.0F) {
    updateFlight(0.0F);
  }
}

void Camera::fit(const Box& box, float least, float most, bool cardOpen) {
  const float scale = view_.frame.fitScale(box, cardOpen);
  focus(box.centre(), std::clamp(scale, least, std::max(least, most)), cardOpen);
}

void Camera::focus(glm::vec2 point, float scale, bool cardOpen) {
  flyTo(cardOpen ? point + view_.frame.cardShift(scale) : point, scale);
}

void Camera::update(float seconds) {
  motion_.pushing = std::exchange(motion_.pushed, false);
  if (flight_) {
    updateFlight(seconds);
    return;
  }
  updateZoom(seconds);
  if (!motion_.held) {
    updateThrow(seconds);
  }
}

void Camera::updateFlight(float seconds) {
  Flight& flight = *flight_;
  flight.passed += seconds;
  const float part = flight.seconds <= 0.0F ? 1.0F : std::min(flight.passed / flight.seconds, 1.0F);
  const float ease = eased(part);
  const float ratio = flight.toScale / flight.fromScale;
  view_.scale = flight.fromScale * std::pow(ratio, ease);
  // The centre moves as a zoom around a still point does, or straight when the scale stays.
  const float way = std::abs(ratio - 1.0F) < 0.01F
                        ? ease
                        : (view_.scale - flight.fromScale) / (flight.toScale - flight.fromScale) *
                              flight.toScale / view_.scale;
  view_.centre = glm::mix(flight.fromCentre, flight.toCentre, way);
  motion_.wantedScale = view_.scale;
  if (part >= 1.0F) {
    flight_.reset();
  }
}

void Camera::updateZoom(float seconds) {
  if (std::abs((motion_.wantedScale / view_.scale) - 1.0F) <= ZoomDone) {
    return;
  }
  const glm::vec2 under = view_.toChart(motion_.anchor);
  view_.scale *= std::pow(motion_.wantedScale / view_.scale, 1.0F - partLeft(ZoomLeft, seconds));
  view_.centre += under - view_.toChart(motion_.anchor);
}

void Camera::updateThrow(float seconds) {
  view_.centre += motion_.speed * seconds;
  motion_.speed *= partLeft(SpeedLeft, seconds);
  const Box box = view_.frame.limits(view_.scale);
  const glm::vec2 inside = glm::clamp(view_.centre, box.min, box.max);
  for (int axis = 0; axis < 2; ++axis) {
    if (inside[axis] != view_.centre[axis]) {
      view_.centre[axis] =
          glm::mix(view_.centre[axis], inside[axis], 1.0F - partLeft(EdgeLeft, seconds));
      motion_.speed[axis] = 0.0F;
    }
  }
}

} // namespace dwe::game::world_chart
