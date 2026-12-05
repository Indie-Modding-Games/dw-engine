#include "field/input/MouseSteering.hpp"

#include <Field.hpp>

#include <glm/geometric.hpp>

#include <algorithm>
#include <variant>

#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"

namespace dwe::app {

void MouseSteering::handle(const platform::Event& event, const FieldFeature& scene, bool orders) {
  if (const auto* button = std::get_if<platform::MouseButtonChanged>(&event);
      button != nullptr && button->button == platform::MouseButton::Left) {
    held_ = button->down && orders;
    heldTicks_ = 0;
    // The release keeps the press's target: a click is a press and a release in the same frame.
    if (button->down) {
      target_ = held_ ? scene.parts().view.camera.pickGround(pointer_) : std::nullopt;
    }
  }
}

std::optional<glm::vec2> MouseSteering::steer(const FieldFeature& scene, glm::vec2 windowSize) {
  if (!held_ || ++heldTicks_ < HoldTicks) {
    return std::nullopt;
  }
  const auto ground = scene.parts().view.camera.pickGround(pointer_);
  if (!ground) {
    return std::nullopt;
  }
  const game::field::Field& field = scene.field();
  glm::vec3 toPointer = *ground - field.actors().host().state().position;
  // At the edge of the window the player walks off that edge, even past the pointer: exits are
  // often there, under ground that the camera never shows.
  const float band = EdgeBand * std::min(windowSize.x, windowSize.y);
  const bool atEdge = pointer_.x < band || pointer_.y < band || pointer_.x > windowSize.x - band ||
                      pointer_.y > windowSize.y - band;
  if (const auto centre = scene.parts().view.camera.pickGround(windowSize * 0.5F);
      atEdge && centre) {
    toPointer = *ground - *centre;
  }
  const float length = std::hypot(toPointer.x, toPointer.z);
  if (length < DeadRadius) {
    return glm::vec2{0.0F};
  }
  const glm::vec3 forward = field.stage().camera().forward();
  const glm::vec2 direction{toPointer.x / length, toPointer.z / length};
  return glm::vec2{glm::dot(direction, glm::vec2{-forward.z, forward.x}),
                   glm::dot(direction, glm::vec2{forward.x, forward.z})};
}

} // namespace dwe::app
