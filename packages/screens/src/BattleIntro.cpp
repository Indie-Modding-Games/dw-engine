#include <BattleIntro.hpp>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::screens {
namespace {

// btl.c: renderFleeBubble: the mark grows and rises for 5 frames from 200 over the enemy's head,
// 10 more a frame, then stands at 250 and pulses through FLEE_BUBBLE_SCALE.
constexpr std::int32_t AngerGrowFrames = 5;
constexpr float AngerBaseLift = 200.0F;
constexpr float AngerRisePerFrame = 10.0F;
constexpr float AngerTopLift = 250.0F;
constexpr std::array<std::int32_t, 10> AngerPulse{100, 104, 108, 112, 116, 120, 116, 112, 108, 104};
constexpr std::int32_t FullPercent = 100;
// The original shows the marks while it loads the battle from the disc (loadBattleData) and takes
// them away once its effects are in memory, which here is at once: they show for a second.
constexpr std::int32_t AngerFrames = 20;
// BTL_handleBattleIntro keeps the banner up for FieldBannerFrames, or until the player has run back
// (the timer jumps to 198), and in any case until every piece is in place.
constexpr std::int32_t PlayerBackFrame = 198;

constexpr std::string_view StepAnger = "anger";
constexpr std::string_view StepBanner = "banner";
constexpr std::string_view StepBurst = "burst";
constexpr std::string_view XField = "x";
constexpr std::string_view YField = "y";
constexpr std::string_view ShownField = "shown";
constexpr double Percent = 100.0;
constexpr double Tenths = 10.0;

double rounded(double value) {
  return std::round(value * Tenths) / Tenths;
}

std::string_view stepName(IntroStep step) {
  switch (step) {
  case IntroStep::Anger:
    return StepAnger;
  case IntroStep::Banner:
    return StepBanner;
  case IntroStep::Burst:
    return StepBurst;
  case IntroStep::Done:
    break;
  }
  return {};
}

std::string packed(const std::vector<BannerPiece>& pieces) {
  std::string text;
  for (const BannerPiece& piece : pieces) {
    std::format_to(std::back_inserter(text), "{:.1f} {:.1f} {:.1f} {:.1f} {} {:.1f} {} ", piece.x,
                   piece.y, piece.width, piece.height, piece.texture, piece.trail,
                   piece.trailLeft ? 1 : 0);
  }
  return text;
}

// The first `count` marks of a list, each shown or not and where, in percent of the window.
void addMarks(ScreenSettings& settings, std::string_view list,
              const std::vector<AngerAnchor>& marks, std::size_t count) {
  for (std::size_t index = 0; index < count; ++index) {
    const AngerAnchor anchor = index < marks.size() ? marks[index] : std::nullopt;
    settings.push_back(
        {.name = listEntryName(list, index, ShownField), .value = anchor.has_value()});
    settings.push_back({.name = listEntryName(list, index, XField),
                        .value = anchor ? rounded(anchor->x * Percent) : 0.0});
    settings.push_back({.name = listEntryName(list, index, YField),
                        .value = anchor ? rounded(anchor->y * Percent) : 0.0});
  }
}

} // namespace

BattleIntro::BattleIntro(std::uint32_t seed, std::vector<BannerPlace> places)
    : banner_(seed, std::move(places)) {}

void BattleIntro::step() {
  switch (step_) {
  case IntroStep::Anger:
    if (++frame_ >= AngerFrames) {
      startBanner();
    }
    return;
  case IntroStep::Banner:
    stepBanner();
    return;
  case IntroStep::Burst:
    if (!banner_.stepBurst()) {
      step_ = IntroStep::Done;
    }
    return;
  case IntroStep::Done:
    return;
  }
}

void BattleIntro::startBanner() {
  step_ = IntroStep::Banner;
  frame_ = 0;
  banner_.start();
}

void BattleIntro::skipAnger() {
  if (step_ == IntroStep::Anger) {
    startBanner();
  }
}

void BattleIntro::playerBack() {
  if (step_ == IntroStep::Banner) {
    frame_ = PlayerBackFrame;
  }
}

// BTL_handleBattleIntro reads BTL_BATTLE_TEXT_FINISHED before the frame's drawing and checks it
// after: the banner bursts two frames after its pieces are in, once its 200 frames are up and the
// NPCs that run off are gone.
void BattleIntro::stepBanner() {
  const bool done = banner_.finished();
  ++frame_;
  banner_.gather();
  if (done && frame_ >= bannerFrames_ && !burstHeld_) {
    step_ = IntroStep::Burst;
    banner_.startBurst();
  }
}

float BattleIntro::angerLift() const {
  if (frame_ < AngerGrowFrames) {
    return AngerBaseLift + (static_cast<float>(frame_ + 1) * AngerRisePerFrame);
  }
  return AngerTopLift;
}

std::int32_t BattleIntro::angerScale() const {
  if (frame_ < AngerGrowFrames) {
    return (frame_ + 1) * FullPercent / AngerGrowFrames;
  }
  return AngerPulse.at(static_cast<std::size_t>(frame_ - AngerGrowFrames) % AngerPulse.size());
}
std::vector<BannerPiece> BattleIntro::pieces() const {
  if (step_ != IntroStep::Banner && step_ != IntroStep::Burst) {
    return {};
  }
  return banner_.pieces();
}

BattleIntroView battleIntroViewOf(const BattleIntro& intro, std::vector<AngerAnchor> anger,
                                  std::vector<AngerAnchor> flee) {
  const bool angry = intro.current() == IntroStep::Anger;
  if (!angry) {
    anger.assign(anger.size(), std::nullopt);
    flee.assign(flee.size(), std::nullopt);
  }
  return {.step = intro.current(),
          .anger = std::move(anger),
          .flee = std::move(flee),
          .angerScale = angry ? intro.angerScale() : 0,
          .flash = intro.flash(),
          .pieces = intro.pieces()};
}

ScreenSettings settingsOf(const BattleIntroView& view, std::size_t enemies) {
  ScreenSettings settings{
      {.name = std::string{IntroStepSetting}, .value = std::string{stepName(view.step)}},
      {.name = std::string{IntroAngerScaleSetting}, .value = static_cast<double>(view.angerScale)},
      {.name = std::string{IntroFlashSetting}, .value = static_cast<double>(view.flash)},
      {.name = std::string{IntroPiecesSetting}, .value = packed(view.pieces)},
  };
  addMarks(settings, IntroAngerList, view.anger, enemies);
  addMarks(settings, IntroFleeList, view.flee, FleeMarkSlots);
  return settings;
}

} // namespace dwe::screens
