#include "loop/FrameTiming.hpp"

#include <CoreLog.hpp>

#include "autotest/Autotest.hpp"
#include "core/settings/SettingsApply.hpp"
#include "dev/control/RemoteControl.hpp"
#include "loop/FrameClock.hpp"
#include "net/CoopLink.hpp"

namespace dwe::app {

namespace {

// The first half second warms up (pipelines, the first uploads): not the game's steady pace.
constexpr std::uint64_t WarmUpTicks = 30;
// At 60 Hz with vsync about half the frames take a little over one tick.
constexpr double SlowFrameSeconds = 1.5 * TickSeconds;

} // namespace

void FrameTiming::start() {
  const double now = deps_.platform.nowSeconds();
  state_.frameSeconds = deps_.clock.lap(now);
  measure(now);
  core::FixedStep& step = deps_.clock.step();
  const int ticks = step.advance(state_.frameSeconds);
  // What is drawn between ticks moves on by the logic's time, capped as the ticks are.
  const double gameSeconds = step.takenSeconds();
  // The game speed and a quick battle run each of the clock's ticks as several of the game's; the
  // sound and the play time keep the clock's.
  const PlaySession* play = deps_.flow.playing();
  const GameSpeedMoment moment{.playing = play != nullptr,
                               .sharedWorld = deps_.coop.sharesWorld(),
                               .battle = play != nullptr ? play->battleSpeedMoment()
                                                         : BattleSpeedMoment{}};
  state_.ticksPerTick =
      deps_.settings.gameSpeed().ticksPerTick(moment, deps_.settings.battleSpeed());
  deps_.settings.showBattleFast();
  steer(ticks * state_.ticksPerTick, gameSeconds * state_.ticksPerTick);
  deps_.sound.update(state_.ticks * TickSeconds / state_.ticksPerTick);
}

void FrameTiming::measure(double now) {
  if (state_.ticksRun < WarmUpTicks) {
    deps_.frameStats.skipNext(1);
  }
  // Frame times are only kept for the autotest's report; a normal session would grow them forever.
  const bool steady = deps_.autotest != nullptr ? deps_.frameStats.add(state_.frameSeconds) : true;
  // A slow frame says when it happened, to tell a hitch of the game from a load or a resize.
  if (state_.frameSeconds > SlowFrameSeconds && state_.ticksRun > 0) {
    if (auto left = slowFrames_.slow(state_.frameSeconds * 1000.0, state_.ticksRun)) {
      core::logInfo("game: slow frame, {:.1f} ms, at tick {}{}{} ({})",
                    state_.frameSeconds * 1000.0, state_.ticksRun, *left,
                    steady ? "" : " (expected: load, resize or capture)", deps_.phases.text());
    }
  }
  deps_.phases.start(now);
}

void FrameTiming::steer(int ticks, double gameSeconds) {
  // The control channel's pause: only the ticks it advances run, and the frame lasts as long.
  if (RemoteControl* control = deps_.control) {
    ticks = control->ticksThisFrame(ticks);
    if (control->paused()) {
      gameSeconds = ticks * TickSeconds;
    }
  }
  if (deps_.autotest != nullptr && !state_.routeOver) {
    if (const int steered = deps_.autotest->ticksThisFrame(ticks); steered < ticks) {
      ticks = steered;
      gameSeconds = ticks * TickSeconds;
    }
  }
  state_.ticks = ticks;
  state_.gameSeconds = gameSeconds;
}

} // namespace dwe::app
