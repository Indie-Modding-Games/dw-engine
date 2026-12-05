#pragma once

#include <cstdint>

namespace dwe::game::tournament {

// STD_tickBattleResultScreen after time ran out: TIME UP (stdtim 002) and, a winner, from frame 60
// the damage box (STD_addTimeoutWindow) until frame 120 or a confirm after 60; a draw keeps the
// text 60 frames or until a confirm, then the drawn match's letters play.
class TimeUpNotice {
public:
  explicit TimeUpNotice(bool draw) : draw_(draw) {}
  void tick(bool confirm);
  [[nodiscard]] bool done() const { return done_; }
  [[nodiscard]] bool boxShown() const { return boxShown_; }
  [[nodiscard]] std::int32_t frame() const { return frame_; }

  static constexpr std::int32_t BoxFrame = 0x3c;
  static constexpr std::int32_t SkipFrom = 0x3d;
  static constexpr std::int32_t WinnerFrames = 0x79;

private:
  bool draw_ = false;
  std::int32_t frame_ = 0;
  bool boxShown_ = false;
  bool done_ = false;
};

} // namespace dwe::game::tournament
