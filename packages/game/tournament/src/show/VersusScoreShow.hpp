#pragma once

#include <cstdint>

namespace dwe::game::tournament {

// vs_scene.c: VS_tickVersusIntro: the rows of the score (VS_STATE_STATE, VS_STATE_ROUND,
// VS_STATE_OFFSET, VS_STATE_TIMER). The row of the round slides out 10 pixels and its flash shows
// for 20 frames; after the battle it slides back with its result, waits 10 frames, and the next one
// slides out and flashes, or after the last one the screen stays 80 frames.
class ScoreRows {
public:
  explicit ScoreRows(std::int32_t battles) : battles_(battles) {}
  // A new showing: VS_playVersusIntroSequence sets VS_STATE_TIMER to 0.
  void restart() { timer_ = 0; }
  // One frame; true when it makes the showing done (VS_STATE_DONE).
  bool tick();
  [[nodiscard]] std::int32_t round() const { return round_; }
  [[nodiscard]] std::int32_t offset() const { return offset_; }
  [[nodiscard]] bool flash() const { return state_ == 1; }

  static constexpr std::int32_t SlideFrames = 10;
  static constexpr std::int32_t FlashFrames = 20;
  static constexpr std::int32_t PauseFrames = 10;
  static constexpr std::int32_t LastFrames = 0x50;

private:
  std::int32_t battles_;
  std::int32_t state_ = 0;
  std::int32_t round_ = 0;
  std::int32_t offset_ = 0;
  std::int32_t timer_ = 0;
};

// vs_scene.c: VS_playVersusIntroSequence, VS_tickVersusIntro, VS_renderVersusIntro: the score of a
// versus series on its own screen, before the first battle (VS_CURRENT_BATTLE -1), after each one
// and after the last. Its rows run on from one showing to the next. It fades in from black over 3
// frames and, but after the last battle, out over 3 more and a frame. One tick per frame of the
// original (20 a second).
class VersusScoreShow {
public:
  enum class Moment : std::uint8_t { First, Between, Last };

  explicit VersusScoreShow(std::int32_t battles) : rows_(battles) {}
  // A new showing: the rows run on.
  void start(Moment moment);
  void tick();
  // VS_STATE_DONE, and the fade out after it.
  [[nodiscard]] bool done() const { return done_ && fadeOut_ >= fadeOutFrames(); }
  [[nodiscard]] Moment moment() const { return moment_; }
  // VS_STATE_ROUND: the row that slides; the rows above it have their result.
  [[nodiscard]] std::int32_t round() const { return rows_.round(); }
  // VS_STATE_OFFSET: how far (pixels) that row stands out, the host's to the right and the guest's
  // to the left.
  [[nodiscard]] std::int32_t offset() const { return rows_.offset(); }
  // VS_renderVersusFlash: the round's flash over that row.
  [[nodiscard]] bool flash() const { return rows_.flash(); }
  // How black the screen is (fadeFromBlack(3), fadeToBlack(3)): 0 to 1.
  [[nodiscard]] float black() const;

  static constexpr std::int32_t FadeFrames = 3;

private:
  [[nodiscard]] std::int32_t fadeOutFrames() const {
    return moment_ == Moment::Last ? 0 : FadeFrames + 1;
  }

  ScoreRows rows_;
  Moment moment_ = Moment::First;
  bool done_ = false;
  std::int32_t shown_ = 0;
  std::int32_t fadeOut_ = 0;
};

} // namespace dwe::game::tournament
