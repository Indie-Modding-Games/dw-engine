#include "runner/SectionWait.hpp"

#include <CoreAssert.hpp>

#include <algorithm>
#include <utility>
#include <variant>

namespace dwe::game::story::runner {

std::optional<ResumeValue> SectionWait::follow(const Wait& wait) {
  if (const auto* source = std::get_if<SourceWait>(&wait)) {
    DWE_ASSERT(source->source != nullptr);
    // A system that is done at once lets the section go on in the same frame, as an order that
    // never set itself active does.
    if (std::optional<ResumeValue> done = source->source->poll()) {
      return done;
    }
    waitSource_ = source->source;
    return std::nullopt;
  }
  if (const auto* until = std::get_if<UntilWait>(&wait)) {
    framesToWait_ = 0;
    waitUntil_ = until->done;
    return std::nullopt;
  }
  const auto& frames = std::get<FrameWait>(wait);
  framesToWait_ = std::max<std::int64_t>(frames.frames, 1);
  waitResult_ = frames.result;
  return std::nullopt;
}

std::optional<ResumeValue> SectionWait::frame() {
  if (waitSource_ != nullptr) {
    // script_interp.c: tickScript runs the next order once the system cleared the active one.
    const std::optional<ResumeValue> done = waitSource_->poll();
    if (done) {
      waitSource_ = nullptr;
    }
    return done;
  }
  // script_interp.c: tickScript counts the wait down and, when it reaches 0, runs the next order in
  // the same frame.
  if (waitUntil_) {
    if (!waitUntil_()) {
      return std::nullopt;
    }
    waitUntil_ = nullptr;
  } else {
    --framesToWait_;
    if (framesToWait_ > 0) {
      return std::nullopt;
    }
  }
  return std::exchange(waitResult_, std::nullopt);
}

void SectionWait::clear() {
  framesToWait_ = 0;
  waitResult_.reset();
  waitSource_ = nullptr;
  waitUntil_ = nullptr;
}

} // namespace dwe::game::story::runner
