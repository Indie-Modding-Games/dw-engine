#include "champion/ChampionFade.hpp"

#include <algorithm>

namespace dwe::game::tournament {

namespace {

// STD_tournamentMain: fadeToBlack(10), fadeFromBlack(15).
constexpr double FadeOutLength = 10.0;
constexpr double FadeInLength = 15.0;

} // namespace

double ChampionFade::blackout() const {
  switch (phase_) {
  case Phase::FadeOut:
    return std::min(1.0, static_cast<double>(frame_) / FadeOutLength);
  case Phase::Settle:
    return 1.0;
  case Phase::FadeIn:
    return std::max(0.0, 1.0 - (static_cast<double>(frame_) / FadeInLength));
  case Phase::Scene:
    break;
  }
  return 0.0;
}

void ChampionFade::next(Phase phase, std::int32_t frames) {
  if (frame_ >= frames) {
    phase_ = phase;
    frame_ = 0;
  }
}

bool ChampionFade::tick() {
  ++frame_;
  switch (phase_) {
  case Phase::FadeOut:
    next(Phase::Settle, FadeOutFrames);
    return false;
  case Phase::Settle:
    next(Phase::FadeIn, SettleFrames);
    return false;
  case Phase::FadeIn:
    next(Phase::Scene, FadeInFrames);
    return false;
  case Phase::Scene:
    break;
  }
  return true;
}

} // namespace dwe::game::tournament
