#pragma once

#include <array>
#include <cstdint>

#include "show/LetterScene.hpp"

namespace dwe::game::tournament {

// The champion's title (STDDAT\CHAMP.TMD, nine objects; std_effect.c: STD_tickChampionScene): the
// letters spin in one after another while a gleam sweeps over each face, then they sink as the
// podium lifts the partner.
class ChampionLetters {
public:
  // A frame of the spin-in; `frame` counts from the scene's start.
  void spinIn(std::int32_t frame);
  // A frame of the lift: 50 down until they are 600 down.
  void sink();
  // The letters shown so far.
  [[nodiscard]] LetterScene scene() const;

  static constexpr std::int32_t Count = 9;

private:
  std::array<bool, Count> shown_{};
  std::array<std::int32_t, Count> spin_{};
  // STD_MODEL_SCENE_STEPS: how far each letter's gleam went.
  std::array<std::int32_t, Count> gleam_{};
  // STD_loadChampionModels: the row starts 200 down.
  std::int32_t y_ = 0xc8;
};

} // namespace dwe::game::tournament
