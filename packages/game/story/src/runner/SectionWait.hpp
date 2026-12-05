#pragma once

#include <SectionHost.hpp>

#include <cstdint>
#include <functional>
#include <optional>

namespace dwe::game::story::runner {

// What the running section waits on: frames, a system, or a check of the field
// (script_interp.c: tickScript).
class SectionWait {
public:
  // Waits on `wait`, a wait for frames, a system or the field; the value to resume with when the
  // section goes on now.
  std::optional<ResumeValue> follow(const Wait& wait);
  // A frame went by: the value to resume the section with once its wait is over, nothing while it
  // holds.
  std::optional<ResumeValue> frame();
  void clear();

private:
  std::int64_t framesToWait_ = 0;
  ResumeValue waitResult_;
  // The system the running section waits on, if any.
  WaitSource* waitSource_ = nullptr;
  // A wait for the field (wait_for_entity), checked once a frame.
  std::function<bool()> waitUntil_;
};

} // namespace dwe::game::story::runner
