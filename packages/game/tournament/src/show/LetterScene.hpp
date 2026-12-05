#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "show/ShowTypes.hpp"

namespace dwe::game::tournament {

// The 3D letters over a match's end, each one object of its model (STDDAT\WIN_LOSE.TMD,
// DRAW.TMD): where it is in the scene's own space (STD_MODEL_SCENE_MATRIX: 1000 in front of the
// eye) and its angles; the projection the scene is drawn with.
struct LetterPose {
  std::size_t object = 0;
  ShowPoint location{};
  ShowPoint rotation{};
  // Its height's scale, 4096 for none (the champion's title is drawn twice as tall).
  std::int32_t scaleY = 0x1000;
  // How many texels to the left of where its face rests the face reads the title's gold strip,
  // 0 at rest (std_effect.c: STD_tickChampionScene: the gleam that sweeps over each letter).
  std::int32_t gleamShift = 0;
};
struct LetterScene {
  std::vector<LetterPose> letters;
  std::int32_t projection = 0;
  // STD_renderLoseScene: the 32 columns of the half-dark wipe, 10 pixels wide from the left edge,
  // their heights from the top (0 to 240).
  std::vector<std::int32_t> wipe;
};

} // namespace dwe::game::tournament
