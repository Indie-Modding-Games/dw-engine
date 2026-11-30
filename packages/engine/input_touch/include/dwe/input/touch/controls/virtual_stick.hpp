#pragma once

#include <dwe/core/math.hpp>
#include <dwe/input/touch/controls/stick.hpp>
#include <dwe/platform/events.hpp>

#include <cstdint>
#include <optional>
#include <vector>

namespace dwe::input::touch {

// The floating stick: the left axes of the touch pad, and its click (walk) for a short push.
class VirtualStick {
public:
  void rest(glm::vec2 center, float radius);
  void grab(std::uint64_t finger, glm::vec2 point);
  void move(glm::vec2 point, std::vector<platform::Event>& out);
  // True when a finger held it.
  bool release(std::vector<platform::Event>& out);

  [[nodiscard]] bool held() const { return finger_.has_value(); }
  [[nodiscard]] bool heldBy(std::uint64_t finger) const { return finger_ == finger; }
  [[nodiscard]] const Stick& stick() const { return stick_; }

private:
  void send(glm::vec2 axes, bool walk, std::vector<platform::Event>& out);

  Stick stick_;
  std::optional<std::uint64_t> finger_;
  glm::vec2 sentAxes_{0.0F};
  bool sentWalk_ = false;
};

} // namespace dwe::input::touch
