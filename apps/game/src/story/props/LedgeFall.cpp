#include "story/props/LedgeFall.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace dwe::app {

namespace {

using session::LedgeMoment;

// Seconds from the first tremor to the crack, and from the crack to the fall of the low parts.
constexpr float CrackAt = 0.7F;
constexpr std::array<float, LedgeParts> LooseAfter{0.0F, 0.12F, 0.22F};
// How far a cracked part leans before it goes, and how it turns and slides on its way down.
constexpr float LeanTime = 0.6F;
constexpr std::array<float, LedgeParts> Lean{-0.06F, -0.04F, 0.0F};
constexpr std::array<float, LedgeParts> TurnPull{-0.75F, 1.1F, -1.4F};
constexpr std::array<float, LedgeParts> Across{-14.0F, -26.0F, -10.0F};
// The tremor and the jolts, in background pixels, and how fast a jolt fades.
constexpr float Tremor = 1.3F;
constexpr float CrackJolt = 3.0F;
constexpr float LandJolt = 4.0F;
constexpr float JoltFade = 7.0F;
constexpr float SettleTime = 0.6F;
// How far the picture goes after those who fall.
constexpr float CameraDown = 16.0F;
constexpr float CameraTime = 0.7F;
// Between two puffs of a trembling ledge, and between two of the cloud it leaves.
constexpr float TremblePuffs = 0.11F;
constexpr float FallPuffs = 0.045F;
constexpr float CloudTime = 1.0F;
constexpr float LandScene = 1.2F;
constexpr int LandingPuffs = 9;
constexpr float CanyonFloor = -6000.0F;

// How many times something that comes every `each` seconds came between two moments.
int timesBetween(float before, float now, float each) {
  return static_cast<int>(std::floor(now / each)) - static_cast<int>(std::floor(before / each));
}

float fallen(float seconds, float pull) {
  return 0.5F * pull * seconds * seconds;
}

glm::vec2 tremorAt(float seconds) {
  constexpr float Turn = 2.0F * std::numbers::pi_v<float>;
  return {std::sin(seconds * Turn * 9.0F), 0.6F * std::sin((seconds * Turn * 13.0F) + 1.0F)};
}

float joltAt(float seconds, float height) {
  constexpr float Turn = 2.0F * std::numbers::pi_v<float>;
  return seconds < 0.0F ? 0.0F
                        : height * std::exp(-seconds * JoltFade) * std::cos(seconds * Turn * 6.0F);
}

} // namespace

void LedgeFall::tremble(const LedgePlace& place) {
  clear();
  moment_ = LedgeMoment::Tremble;
  place_ = place;
}

void LedgeFall::fall() {
  if (!moment_) {
    return;
  }
  if (!std::exchange(times_.broken, true)) {
    times_.crack = 0.0F;
  }
  moment_ = LedgeMoment::Break;
  times_.moment = 0.0F;
  rubble_.throwStones(place_.crack, 7, 700.0F);
  rubble_.throwStones(place_.rim, 5, 300.0F);
}

void LedgeFall::land(float seconds, std::span<const glm::vec3> feet) {
  clear();
  moment_ = LedgeMoment::Land;
  times_.lands = seconds;
  feet_.assign(feet.begin(), feet.end());
  rubble_.clear(feet_.empty() ? 0.0F : feet_.front().y);
}

void LedgeFall::clear() {
  moment_.reset();
  times_ = {};
  feet_.clear();
  rubble_.clear(CanyonFloor);
}

void LedgeFall::advance(float seconds) {
  if (!moment_) {
    return;
  }
  const float before = times_.moment;
  times_.moment += seconds;
  if (times_.broken) {
    times_.crack += seconds;
  }
  rubble_.advance(seconds);
  if (*moment_ == LedgeMoment::Tremble) {
    advanceTremble(before);
  } else if (*moment_ == LedgeMoment::Break) {
    advanceFall(before);
  } else {
    advanceLanding(before);
  }
}

void LedgeFall::advanceTremble(float before) {
  for (int left = timesBetween(before, times_.moment, TremblePuffs); left > 0; --left) {
    rubble_.puff(place_.crack.at(rubble_.pick(4)), 70.0F, 0.5F);
    rubble_.throwStones(place_.rim, 1, 0.0F);
  }
  if (!times_.broken && times_.moment >= CrackAt) {
    times_.broken = true;
    times_.crack = times_.moment - CrackAt;
    for (const glm::vec3 at : place_.crack) {
      rubble_.puff(at, 60.0F, 1.1F);
    }
    rubble_.throwStones(place_.crack, 6, 500.0F);
  }
}

void LedgeFall::advanceFall(float before) {
  if (before >= CloudTime) {
    return;
  }
  for (int left = timesBetween(before, times_.moment, FallPuffs); left > 0; --left) {
    const auto part = rubble_.pick(2);
    rubble_.puff(place_.parts.at(part) - glm::vec3{0.0F, rubble_.roll(0.0F, 420.0F), 0.0F}, 330.0F,
                 rubble_.roll(1.5F, 2.6F));
  }
}

void LedgeFall::advanceLanding(float before) {
  if (before < times_.lands && times_.moment >= times_.lands) {
    for (const glm::vec3 feet : feet_) {
      for (int i = 0; i < LandingPuffs; ++i) {
        rubble_.puff(feet, 210.0F, rubble_.roll(1.0F, 1.8F));
      }
    }
    rubble_.throwStones(feet_, 7, 650.0F);
  }
  if (times_.moment >= times_.lands + LandScene) {
    clear();
  }
}

LedgePartMove LedgeFall::part(std::size_t part) const {
  if (!times_.broken) {
    return {};
  }
  const float lean = Lean.at(part) * glm::smoothstep(0.0F, LeanTime, times_.crack);
  const bool withPlayer = part == 0;
  const float loose = withPlayer ? (*moment_ == LedgeMoment::Break ? times_.moment : 0.0F)
                                 : std::max(times_.crack - LooseAfter.at(part), 0.0F);
  return {.down = fallen(loose, session::LedgePull),
          .turn = lean + fallen(loose, TurnPull.at(part)),
          .across = Across.at(part) * loose};
}

std::optional<float> LedgeFall::landingFloor() const {
  const bool lands =
      moment_ && (*moment_ == LedgeMoment::Land || *moment_ == LedgeMoment::LandAlone);
  return lands && !feet_.empty() ? std::optional{feet_.front().y} : std::nullopt;
}

glm::vec2 LedgeFall::shake() const {
  if (!moment_) {
    return glm::vec2{0.0F};
  }
  glm::vec2 moved{0.0F, joltAt(times_.crack, times_.broken ? CrackJolt : 0.0F)};
  switch (*moment_) {
  case LedgeMoment::Tremble:
    moved += tremorAt(times_.moment) * (Tremor * glm::smoothstep(0.0F, CrackAt, times_.moment));
    break;
  case LedgeMoment::Break:
    moved += tremorAt(times_.moment) *
             (Tremor * (1.0F - glm::smoothstep(0.0F, SettleTime, times_.moment)));
    moved.y -= CameraDown * glm::smoothstep(0.0F, CameraTime, times_.moment);
    break;
  case LedgeMoment::Land:
  case LedgeMoment::LandAlone:
    moved.y += joltAt(times_.moment - times_.lands, LandJolt);
    break;
  }
  return moved;
}

} // namespace dwe::app
