#include <CareFrame.hpp>
#include <Partner.hpp>
#include <PartnerDays.hpp>

#include <cstdint>

namespace dwe::game::partner {

namespace {

// A care-free partner's frame: none of the needs run, its lifetime does.
void stepCareFree(PartnerCore& core, const FrameTime& time) {
  PartnerHealth health{core};
  core.clampBoundaries();
  PartnerMood{core}.tickTimers();
  health.tickUnhappyLifetime(time);
  if (!health.inProtectedHour(time.hour)) {
    core.state.life.protectedHour.reset();
  }
}

// The care rules of a frame (partner_impl.c: tickConditions, tickPoopingMechanic), in the
// original's order.
void stepCare(PartnerCore& core, const FrameTime& time, const CareContext& context) {
  PartnerHealth health{core};
  health.tickDeath(time, context);
  if (!core.alive()) {
    return;
  }
  if (core.careFree()) {
    stepCareFree(core, time);
    return;
  }
  PartnerRest{core}.tick(time);
  health.tickSickness(time, context);
  if (!core.alive()) {
    return;
  }
  PartnerMood mood{core};
  mood.tickTiredness(time, context);
  PartnerHunger{core}.tick(time);
  mood.tickSulking(time);
  core.clampBoundaries();
  mood.tickTimers();
  health.tickUnhappyLifetime(time);
  PartnerToilet toilet{core};
  // The hour after waking holds back the virus form too, and ends when the hour does.
  if (!health.inProtectedHour(time.hour)) {
    core.state.life.protectedHour.reset();
    toilet.tickVirusBar();
  }
  toilet.tick(time, context);
}

} // namespace

void Partner::tick(const ruleset::GameClock& clock, const ruleset::ClockAdvance& advance,
                   const CareContext& context) {
  if (core_.species == nullptr || advance.frames <= 0) {
    return;
  }
  core_.useClock(clock);
  const std::int64_t last = clock.elapsedFrames();
  PartnerDays days{core_};
  for (std::int64_t frame = last - advance.frames + 1; frame <= last && alive(); ++frame) {
    const FrameTime time = frameAt(frame, core_.clockRules);
    days.stepClock(time);
    if (context.partnerNormal) {
      stepCare(core_, time, context);
    }
  }
}

} // namespace dwe::game::partner
