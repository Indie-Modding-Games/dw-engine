#include "controls/ScreenTap.hpp"

#include <algorithm>
#include <limits>
#include <utility>
#include <variant>

namespace dwe::input::touch {

namespace {

// A place no button is at.
constexpr glm::vec2 Nowhere{-1.0F, -1.0F};

bool isPointer(const platform::Event& event) {
  return std::holds_alternative<platform::MouseMoved>(event) ||
         std::holds_alternative<platform::MouseButtonChanged>(event);
}

glm::vec2 insideOf(const ScreenButton& button, glm::vec2 point) {
  // Its far edges are already outside for the pointer.
  return glm::clamp(point, button.low, glm::max(button.low, button.high - glm::vec2{1.0F}));
}

} // namespace

bool ScreenTap::press(std::uint64_t finger, glm::vec2 point, std::span<const ScreenButton> buttons,
                      float reach) {
  const ScreenButton* nearest = nullptr;
  float best = std::numeric_limits<float>::max();
  for (const ScreenButton& button : buttons) {
    const float distance = glm::length(point - glm::clamp(point, button.low, button.high));
    if (distance <= reach && distance < best) {
      nearest = &button;
      best = distance;
    }
  }
  if (nearest == nullptr) {
    return false;
  }
  if (!held_) {
    held_ = Held{.finger = finger, .button = *nearest, .reach = reach};
    send(insideOf(*nearest, point), true);
  }
  return true;
}

void ScreenTap::lift(std::optional<glm::vec2> point) {
  if (!held_) {
    return;
  }
  const Held held = *std::exchange(held_, std::nullopt);
  const glm::vec2 inside = insideOf(held.button, point.value_or(Nowhere));
  const bool on = point && glm::length(*point - inside) <= held.reach + 1.0F;
  send(on ? inside : Nowhere, false);
}

void ScreenTap::claim(std::vector<platform::Event>& events, bool holdsFinger) {
  if (std::exchange(used_, false) || holdsFinger) {
    std::erase_if(events, isPointer);
  }
  events.insert(events.end(), events_.begin(), events_.end());
  events_.clear();
}

void ScreenTap::send(glm::vec2 point, bool down) {
  events_.emplace_back(platform::MouseMoved{.x = point.x, .y = point.y});
  events_.emplace_back(
      platform::MouseButtonChanged{.button = platform::MouseButton::Left, .down = down});
}

} // namespace dwe::input::touch
