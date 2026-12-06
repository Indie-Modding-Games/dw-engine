#pragma once

#include <cstdint>

namespace dwe::game::tournament {

// STD_tournamentMain after the final: fadeToBlack(10), the board swapped for the podium while the
// screen is black, fadeFromBlack(15), then the champion scene.
class ChampionFade {
public:
  // One frame; true once the scene runs (this frame is the scene's).
  bool tick();
  // How black the screen is, 0 to 1.
  [[nodiscard]] double blackout() const;
  [[nodiscard]] bool podiumShown() const { return phase_ != Phase::FadeOut; }
  [[nodiscard]] bool inScene() const { return phase_ == Phase::Scene; }

  // STD_tournamentMain: the frames of each step before the scene.
  static constexpr std::int32_t FadeOutFrames = 0xb;
  static constexpr std::int32_t SettleFrames = 2;
  static constexpr std::int32_t FadeInFrames = 0x10;

private:
  enum class Phase : std::uint8_t { FadeOut, Settle, FadeIn, Scene };
  void next(Phase phase, std::int32_t frames);

  Phase phase_ = Phase::FadeOut;
  std::int32_t frame_ = 0;
};

} // namespace dwe::game::tournament
