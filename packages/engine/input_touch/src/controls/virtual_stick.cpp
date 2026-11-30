#include <dwe/input/touch/controls/touch_pad.hpp>
#include <dwe/input/touch/controls/virtual_stick.hpp>

#include <algorithm>

#include "touch_constants.hpp"

namespace dwe::input::touch {

void VirtualStick::rest(glm::vec2 center, float radius) {
  stick_.radius = radius;
  if (!stick_.active) {
    stick_.center = stick_.knob = center;
  }
}

void VirtualStick::grab(std::uint64_t finger, glm::vec2 point) {
  finger_ = finger;
  stick_.active = true;
  stick_.center = stick_.knob = point;
}

void VirtualStick::move(glm::vec2 point, std::vector<platform::Event>& out) {
  const glm::vec2 offset = point - stick_.center;
  const float reach = glm::length(offset);
  const float push = std::min(reach / stick_.radius, 1.0F);
  stick_.knob = reach > stick_.radius ? stick_.center + offset / reach * stick_.radius : point;
  if (reach > stick_.radius * StickFollowReach) {
    stick_.center += offset / reach * (reach - (stick_.radius * StickFollowReach));
  }
  const glm::vec2 axes = push > StickDeadzone ? offset / reach : glm::vec2{0.0F};
  send(axes, push > StickDeadzone && push < WalkReach, out);
}

void VirtualStick::send(glm::vec2 axes, bool walk, std::vector<platform::Event>& out) {
  if (axes.x != sentAxes_.x) {
    out.emplace_back(platform::GamepadAxisMoved{
        .id = TouchPadId, .axis = platform::GamepadAxis::LeftX, .value = axes.x});
  }
  if (axes.y != sentAxes_.y) {
    out.emplace_back(platform::GamepadAxisMoved{
        .id = TouchPadId, .axis = platform::GamepadAxis::LeftY, .value = axes.y});
  }
  sentAxes_ = axes;
  if (walk != sentWalk_) {
    out.emplace_back(platform::GamepadButtonChanged{
        .id = TouchPadId, .button = platform::GamepadButton::LeftStick, .down = walk});
    sentWalk_ = walk;
  }
}

bool VirtualStick::release(std::vector<platform::Event>& out) {
  const bool wasHeld = held();
  if (wasHeld) {
    finger_.reset();
    stick_.active = false;
  }
  send(glm::vec2{0.0F}, false, out);
  return wasHeld;
}

} // namespace dwe::input::touch
