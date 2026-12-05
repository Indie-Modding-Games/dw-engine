#pragma once

#include <CurlingTypes.hpp>

#include <cstdint>
#include <span>
#include <vector>

namespace dwe::game::curling {

// What a frame of the match tells the app: the sounds, the prompts, the hint pages, the camera and
// the animations, in the order the original starts them.
class EventLog {
public:
  void clear() { events_.clear(); }
  void emit(CurlingEvent::Kind kind, std::int32_t a = 0, std::int32_t b = 0) {
    events_.push_back({.kind = kind, .a = a, .b = b});
  }
  void sound(std::int32_t bank, std::int32_t id) { emit(CurlingEvent::Kind::Sound, bank, id); }
  void camera(Point at) { emit(CurlingEvent::Kind::Camera, at.x, at.z); }
  void animate(std::int32_t who, std::int32_t animation) {
    emit(CurlingEvent::Kind::Animation, who, animation);
  }
  [[nodiscard]] std::span<const CurlingEvent> events() const { return events_; }

private:
  std::vector<CurlingEvent> events_;
};

} // namespace dwe::game::curling
