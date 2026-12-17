#include "champion/ChampionLetters.hpp"

#include <cstddef>

#include "champion/ChampionCamera.hpp"
#include "show/ShowMath.hpp"

namespace dwe::game::tournament {

namespace {

using show::AngleMask;
// STD_loadChampionModels: the letters' row 1980 into the scene.
constexpr std::int32_t LettersZ = 0x7bc;
constexpr std::array<std::int32_t, ChampionLetters::Count> LetterX{
    -0x2f8, -0x230, -0x168, -0xa0, 0x28, 0xbe, 0x168, 0x230, 0x2e4};
constexpr std::int32_t LetterScaleY = 0x2000;
// STD_tickChampionScene: each letter starts its spin 5 frames after the one before, shows 5
// frames into it and stops at 20.
constexpr std::int32_t LetterGap = 5;
constexpr std::int32_t SpinFrames = 0x14;
constexpr std::int32_t SpinStep = 0x200;
// STD_tickChampionScene: from frame 0x3d each letter in turn, one frame apart, copies a 6-wide
// column of the gold strip into its own face, 2 columns further left each frame for 10 frames,
// then the resting column again (MoveImage from x 0x378 - (step + 1) * 2; the strip is 4-bit, 4
// texels a column).
constexpr std::int32_t GleamFrom = 0x3d;
constexpr std::int32_t GleamSteps = 0xb;
constexpr std::int32_t GleamColumnTexels = 4 * 2;
// The lift: 50 a frame until they are 600 down.
constexpr std::int32_t SinkStep = 0x32;
constexpr std::int32_t Lowest = 0x258;

// The column a letter's face shows after `steps` copies: the resting one before the first and
// after the last.
std::int32_t gleamShift(std::int32_t steps) {
  return steps > 0 && steps < GleamSteps ? steps * GleamColumnTexels : 0;
}

} // namespace

void ChampionLetters::spinIn(std::int32_t frame) {
  for (std::int32_t i = 0; i < Count; ++i) {
    const auto at = static_cast<std::size_t>(i);
    if (frame >= i + GleamFrom && gleam_.at(at) < GleamSteps) {
      ++gleam_.at(at);
    }
    if (frame < i * LetterGap) {
      continue;
    }
    if (frame == i * LetterGap + LetterGap) {
      shown_.at(at) = true;
    }
    spin_.at(at) = frame >= i * LetterGap + SpinFrames ? 0 : (spin_.at(at) + SpinStep) & AngleMask;
  }
}

void ChampionLetters::sink() {
  if (y_ < Lowest) {
    y_ += SinkStep;
  }
}

LetterScene ChampionLetters::scene() const {
  LetterScene scene{.letters = {}, .projection = ChampionProjection, .wipe = {}};
  for (std::int32_t i = 0; i < Count; ++i) {
    const auto at = static_cast<std::size_t>(i);
    if (shown_.at(at)) {
      scene.letters.push_back({.object = at,
                               .location = {LetterX.at(at), y_, LettersZ},
                               .rotation = {0, spin_.at(at), 0},
                               .scaleY = LetterScaleY,
                               .gleamShift = gleamShift(gleam_.at(at))});
    }
  }
  return scene;
}

} // namespace dwe::game::tournament
