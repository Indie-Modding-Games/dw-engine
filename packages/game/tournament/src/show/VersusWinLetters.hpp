#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "show/LetterScene.hpp"
#include "show/ShowTypes.hpp"

namespace dwe::game::tournament {

// vs_hud.c: VS_loadStageModels, VS_addResultModelScene, VS_tickResultModelScene: the winner's
// letters of a versus battle (STDDAT\1P2PWIN.TMD: "1P" is objects 0 and 1, "2P" 2 and 3, "WIN" 4 to
// 6). The five letters wait far behind the eye; from frame 61 one every 6 frames flies in 66 a
// frame and spins to rest upright, the first and the last sliding sideways as they turn.
class VersusWinLetters {
public:
  // `winner` 0 for the host's fighter (ENTITY_TABLE[1]), 1 for the guest's.
  explicit VersusWinLetters(std::size_t winner);
  void tick();
  [[nodiscard]] LetterScene scene() const;
  [[nodiscard]] std::size_t winner() const { return winner_; }
  // VS_setVersusModelSceneTimer: the series' end shows them from frame 60
  // (VS_playVersusIntroSequence).
  void setFrame(std::int32_t frame) { frame_ = frame; }

  static constexpr std::size_t Objects = 7;

private:
  std::size_t winner_;
  std::int32_t frame_ = 0;
  std::array<std::int32_t, 5> steps_{};
  std::array<ShowPoint, 5> locations_{};
  std::array<ShowPoint, 5> rotations_{};
};

} // namespace dwe::game::tournament
