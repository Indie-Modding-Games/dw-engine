#pragma once

#include <RulesetRandom.hpp>

#include <array>
#include <cstdint>

#include "show/LetterScene.hpp"

namespace dwe::game::tournament {

enum class MatchEnding : std::uint8_t { Won, Lost, Drawn };

// STD_addWinScene/STD_tickWinScene, STD_addLoseScene/STD_tickLoseScene,
// STD_loadVersusSceneModel/STD_tickVersusModelScene: one frame at a time from the moment the match
// is decided.
class MatchLetters {
public:
  MatchLetters(MatchEnding ending, ruleset::Random& random);
  void tick();
  [[nodiscard]] LetterScene scene() const;
  [[nodiscard]] MatchEnding ending() const { return ending_; }
  // STD_isVersusModelSceneFinished: the drawn match's letters are in.
  [[nodiscard]] bool finished() const;
  // vs_hud.c: VS_setVersusModelSceneTimer: the versus' series end starts the drawn letters at
  // frame -10 (VS_playVersusIntroSequence).
  void setFrame(std::int32_t frame) { frame_ = frame; }

private:
  void tickWon();
  void tickLost();
  void tickDrawn();
  [[nodiscard]] LetterScene wonScene() const;
  [[nodiscard]] LetterScene lostScene() const;
  [[nodiscard]] LetterScene drawnScene() const;

  MatchEnding ending_;
  std::int32_t frame_ = 0;
  std::array<std::int32_t, 4> steps_{};
  std::array<std::int32_t, 4> z_{};
  std::array<std::int32_t, 32> wipe_{};
  std::array<std::int32_t, 32> order_{};
  std::array<std::int32_t, 4> drawX_{};
};

} // namespace dwe::game::tournament
