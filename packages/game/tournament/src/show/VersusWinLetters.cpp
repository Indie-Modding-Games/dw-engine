#include "show/VersusWinLetters.hpp"

#include <algorithm>

#include "show/SpinCurves.hpp"

namespace dwe::game::tournament {

namespace {

// vs_hud.c: VS_RESULT_MODEL_INDICES: the objects of "1P WIN" and of "2P WIN", in their order.
constexpr std::array<std::array<std::size_t, 5>, 2> VersusLetterObjects{
    {{0, 1, 4, 5, 6}, {2, 3, 4, 5, 6}}};

// VS_loadStageModels: the first letter's x off the slide differs for the two winners
// (VS_D_800729CC, VS_D_800729F8).
constexpr std::array<std::int32_t, 2> FirstSlideFrom{0x134, 0x140};
constexpr std::int32_t LastSlideFrom = 0x111;

} // namespace

VersusWinLetters::VersusWinLetters(std::size_t winner) : winner_(std::min<std::size_t>(winner, 1)) {
  // VS_addResultModelScene: each letter 0x4d0 behind the eye's scene, at its own x.
  constexpr std::array<std::int32_t, 5> StartX{-0x154, -0x9b, 0, 0x84, 0xfd};
  for (std::size_t i = 0; i < locations_.size(); ++i) {
    locations_.at(i) = {StartX.at(i), 0, -0x4d0};
  }
}

void VersusWinLetters::tick() {
  const show::SpinCurves& curves = show::spinCurves();
  if (frame_ < 0xa0) {
    ++frame_;
  }
  for (std::size_t i = 0; i < locations_.size(); ++i) {
    if (frame_ <= static_cast<std::int32_t>(i) * 6 + 0x3c) {
      continue;
    }
    ShowPoint& at = locations_.at(i);
    if (at[2] < 0xdc) {
      at[2] += 0x42;
    }
    if (steps_.at(i) < 0x14) {
      ++steps_.at(i);
    }
    const auto step = static_cast<std::size_t>(steps_.at(i));
    rotations_.at(i) = {curves.rotationX.at(step), curves.rotationY.at(step), 0};
    if (i == 0) {
      at[0] = curves.slide.at(step) - FirstSlideFrom.at(winner_);
    } else if (i == 4) {
      at[0] = LastSlideFrom - curves.slide.at(step);
    }
  }
}

LetterScene VersusWinLetters::scene() const {
  // VS_renderResultModelScene: projection 0x15e.
  LetterScene scene;
  scene.projection = 0x15e;
  for (std::size_t i = 0; i < locations_.size(); ++i) {
    scene.letters.push_back({.object = VersusLetterObjects.at(winner_).at(i),
                             .location = locations_.at(i),
                             .rotation = rotations_.at(i)});
  }
  return scene;
}

} // namespace dwe::game::tournament
