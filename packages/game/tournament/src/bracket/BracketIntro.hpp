#pragma once

#include <algorithm>
#include <cstdint>

namespace dwe::game::tournament::bracket {

inline constexpr std::int32_t IntroFrames = 120;

// STD_addBracketIntro and STD_tickBracketIntro: the grade's card over the dark board, then the
// card, the shade and the board's darkening fade from frame 101, 8 a frame.
class BracketIntro {
public:
  void start(std::int32_t& fade) {
    active_ = true;
    frames_ = 0;
    fade = Full;
    card_ = Full;
    shade_ = Full;
  }
  void stop() { active_ = false; }
  void tick(std::int32_t& fade) {
    frames_ = std::min(frames_ + 1, IntroFrames);
    if (frames_ < FadeFrame) {
      return;
    }
    fade = std::max(fade - FadeStep, 0);
    if (shade_ > ShadeFloor) {
      shade_ -= FadeStep;
    }
    card_ = std::max(card_ - FadeStep, 0);
  }
  [[nodiscard]] bool active() const { return active_; }
  [[nodiscard]] bool done() const { return frames_ >= IntroFrames; }
  // The card's and shade's brightness while it shows (MAIN_D_80135166, MAIN_D_80135165).
  [[nodiscard]] std::int32_t card() const { return active_ ? card_ : 0; }
  [[nodiscard]] std::int32_t shade() const { return active_ ? shade_ : 0; }

private:
  static constexpr std::int32_t Full = 0x80;
  static constexpr std::int32_t FadeFrame = 0x65;
  static constexpr std::int32_t FadeStep = 8;
  static constexpr std::int32_t ShadeFloor = 8;

  bool active_ = false;
  std::int32_t frames_ = IntroFrames;
  std::int32_t card_ = 0;
  std::int32_t shade_ = 0;
};

} // namespace dwe::game::tournament::bracket
