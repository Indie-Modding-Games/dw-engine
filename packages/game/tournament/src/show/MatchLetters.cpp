#include "show/MatchLetters.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

#include "show/SpinCurves.hpp"

namespace dwe::game::tournament {

namespace {

// std_hud.c: STD_LOSE_DROP_Y, STD_LOSE_TILT, STD_VERSUS_MODEL_TARGET_X.
constexpr std::array<std::int32_t, 24> LoseDropY{-700, -692, -668, -628, -572, -500, -412, -308,
                                                 -188, -52,  100,  67,   44,   31,   28,   31,
                                                 44,   67,   100,  86,   82,   86,   100,  0};
constexpr std::array<std::int32_t, 14> LoseTilt{5,     0x14,  0x2f,  0x53,  0x82,  0xbc,  0x100,
                                                0x14e, 0x1a7, 0x20a, 0x278, 0x2f0, 0x372, 0x400};
constexpr std::array<std::int32_t, 4> DrawTargetX{-273, -86, 94, 272};

} // namespace

MatchLetters::MatchLetters(MatchEnding ending, ruleset::Random& random) : ending_(ending) {
  if (ending_ == MatchEnding::Won) {
    // STD_addWinScene: the four letters far behind the eye.
    z_.fill(-0x30c);
  } else if (ending_ == MatchEnding::Lost) {
    // STD_addLoseScene: the wipe's columns in a random order.
    for (std::size_t i = 0; i < order_.size(); ++i) {
      order_.at(i) = static_cast<std::int32_t>(i);
    }
    for (std::size_t i = 0; i < order_.size(); ++i) {
      std::swap(order_.at(i), order_.at(static_cast<std::size_t>(random.below(0x20))));
    }
  } else {
    // STD_loadVersusSceneModel: the letters off to the right.
    drawX_.fill(0x3e8);
  }
}

void MatchLetters::tick() {
  switch (ending_) {
  case MatchEnding::Won:
    tickWon();
    break;
  case MatchEnding::Lost:
    tickLost();
    break;
  case MatchEnding::Drawn:
    tickDrawn();
    break;
  }
}

void MatchLetters::tickWon() {
  // STD_tickWinScene: from frame 61 a letter every 6 frames flies in spinning.
  if (frame_ < 0xa0) {
    ++frame_;
  }
  for (std::size_t i = 0; i < 4; ++i) {
    if (frame_ <= static_cast<std::int32_t>(i) * 6 + 0x3c) {
      continue;
    }
    if (z_.at(i) < 0xdc) {
      z_.at(i) += 0x32;
    }
    if (steps_.at(i) < 0x14) {
      ++steps_.at(i);
    }
  }
}

void MatchLetters::tickLost() {
  // STD_tickLoseScene: the four letters drop one after another from frame 61, the wipe's
  // groups follow each letter's eleventh step; then they tilt and drop out.
  if (frame_ < 0x8c) {
    ++frame_;
  }
  constexpr std::array<std::int32_t, 4> Starts{0x3d, 0x40, 0x43, 0x46};
  for (std::size_t i = 0; i < 4; ++i) {
    if (frame_ >= Starts.at(i) && steps_.at(i) < 0x16) {
      ++steps_.at(i);
    }
  }
  for (std::size_t i = 0; i < 4; ++i) {
    if (steps_.at(i) < 0xb) {
      continue;
    }
    for (std::size_t j = 0; j < 8; ++j) {
      std::int32_t& height = wipe_.at(static_cast<std::size_t>(order_.at(j + (i * 8))));
      if (height < 0xf0) {
        height += 0x3c;
      }
    }
  }
  if (frame_ == 0x7f) {
    steps_.at(0) = 0;
  }
}

void MatchLetters::tickDrawn() {
  // STD_tickVersusModelScene: a letter every 5 frames slides in 200 a frame.
  ++frame_;
  for (std::size_t i = 0; i < 4; ++i) {
    if (frame_ > static_cast<std::int32_t>(i) * 5) {
      drawX_.at(i) = std::max(drawX_.at(i) - 200, DrawTargetX.at(i));
    }
  }
}

bool MatchLetters::finished() const {
  return ending_ == MatchEnding::Drawn && frame_ >= 0x51;
}

LetterScene MatchLetters::scene() const {
  switch (ending_) {
  case MatchEnding::Won:
    return wonScene();
  case MatchEnding::Lost:
    return lostScene();
  case MatchEnding::Drawn:
    break;
  }
  return drawnScene();
}

LetterScene MatchLetters::wonScene() const {
  const show::SpinCurves& curves = show::spinCurves();
  constexpr std::array<std::int32_t, 4> StartX{-0xfa, -0x32, 0x64, 0x104};
  LetterScene scene;
  scene.projection = 0x15e;
  for (std::size_t i = 0; i < 4; ++i) {
    const auto step = static_cast<std::size_t>(steps_.at(i));
    const bool moving = frame_ > static_cast<std::int32_t>(i) * 6 + 0x3c;
    std::int32_t x = StartX.at(i);
    if (moving && i == 0) {
      x = curves.slide.at(step) - 0xe6;
    } else if (moving && i == 3) {
      x = 0x118 - curves.slide.at(step);
    }
    scene.letters.push_back({.object = i,
                             .location = {x, 0, z_.at(i)},
                             .rotation = {moving ? curves.rotationX.at(step) : 0,
                                          moving ? curves.rotationY.at(step) : 0, 0}});
  }
  return scene;
}

LetterScene MatchLetters::lostScene() const {
  LetterScene scene;
  scene.projection = 0x15e;
  std::int32_t tilt = 0;
  if (frame_ >= 0x74) {
    tilt = LoseTilt.at(static_cast<std::size_t>(std::min(frame_, 0x81) - 0x74));
  }
  for (std::size_t i = 0; i < 4; ++i) {
    std::int32_t y = LoseDropY.at(static_cast<std::size_t>(steps_.at(i)));
    if (frame_ >= 0x80) {
      y = LoseDropY.at(static_cast<std::size_t>(steps_.at(0))) + 0x320;
    }
    scene.letters.push_back({.object = 4 + i, .location = {0, y, 0xdc}, .rotation = {tilt, 0, 0}});
  }
  scene.wipe.assign(wipe_.begin(), wipe_.end());
  return scene;
}

LetterScene MatchLetters::drawnScene() const {
  LetterScene scene;
  scene.projection = 0x200;
  for (std::size_t i = 0; i < 4; ++i) {
    scene.letters.push_back({.object = i, .location = {drawX_.at(i), 0x78, 0x280}, .rotation = {}});
  }
  return scene;
}

} // namespace dwe::game::tournament
