#pragma once

#include <cstdint>

namespace dwe::input::touch {

// The buttons are full while touched and fade to a quiet outline a few seconds after the last
// touch.
class IdleFade {
public:
  // A finger touched the controls since the last frame.
  void touch() { touched_ = true; }
  // The seconds since the previous frame (0 on the first).
  float frame(std::uint64_t nowMs, bool held);
  [[nodiscard]] float opacity(std::uint64_t nowMs) const;

private:
  std::uint64_t lastTouchMs_ = 0;
  std::uint64_t lastFrameMs_ = 0;
  bool touched_ = false;
};

} // namespace dwe::input::touch
