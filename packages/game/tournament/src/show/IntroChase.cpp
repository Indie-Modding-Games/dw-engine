#include "show/IntroChase.hpp"

#include <CoreOriginalMath.hpp>

#include <algorithm>
#include <cstdlib>

#include "show/ShowMath.hpp"

namespace dwe::game::tournament {

namespace {

using core::original::lerp;

// STD_getFighterDistance: how far `at` has come from `from` toward `to`, in hundredths.
std::int32_t progress(ArenaPoint from, ArenaPoint to, ArenaPoint at) {
  const std::int32_t whole = show::groundDistance(to.x - from.x, to.z - from.z);
  if (whole == 0) {
    return 100;
  }
  return show::groundDistance(from.x - at.x, from.z - at.z) * 100 / whole;
}

// The chase's distance: ((height + radius) / 2) * scale / 450.
std::int32_t chaseDistance(ShowBody body, std::int32_t scale) {
  return ((body.height + body.radius) / 2) * scale / 450;
}

} // namespace

void IntroChase::start(IntroCast& cast, std::size_t f) {
  const IntroFighter& desc = cast.fighter(f);
  from_ = cast.figure(f).position;
  cast.play(f, IntroStanceClip);
  timer_ = 0;
  phase_ = 0;
  const std::int32_t yaw = (f == 0 ? -0x638 : 0x638) + desc.yaw;
  const std::int32_t height = -(desc.body.height * 2) / 3;
  view_ = show::viewFromBone(show::defaultBones(cast.figure(f).position, desc.body), 0, yaw,
                             chaseDistance(desc.body, 0x5aa));
  view_.eye[1] = std::min((height * 3) / 10, -0xb4);
}

void IntroChase::startRun(IntroCast& cast, std::size_t f) {
  if (timer_ == 0) {
    cast.play(f, IntroRunClip);
    timer_ = 20;
  }
}

bool IntroChase::follow(const IntroCast& cast, std::size_t f,
                        const std::optional<ShowBones>& bones) {
  const IntroFigure& figure = cast.figure(f);
  const std::int32_t done = progress(from_, cast.mark(f), figure.position);
  if (done >= 0x23) {
    from_ = figure.position;
    phase_ = 1;
    return false;
  }
  const ShowBody body = cast.fighter(f).body;
  std::int32_t yaw =
      f != 0 ? lerp(0x638, 0x293, 0, 0x23, done) : lerp(-0x638, -0x293, 0, 0x23, done);
  yaw += figure.yaw;
  const std::int32_t height = -(body.height * 7) / 10;
  view_ = show::viewFromBone(cast.bonesOf(f, bones), 0, yaw, chaseDistance(body, 0x5aa));
  view_.eye[1] = std::min((height * 7) / 10, -0xb4);
  ++timer_;
  return true;
}

void IntroChase::closeIn(IntroCast& cast, std::size_t f, const std::optional<ShowBones>& bones) {
  const IntroFigure& figure = cast.figure(f);
  const ArenaPoint mark = cast.mark(f);
  // STD_updateCameraLerp: up and round to the fighter's front as it closes in.
  const std::int32_t t = progress(from_, mark, figure.position);
  const std::int32_t base = chaseDistance(cast.fighter(f).body, 0x62c);
  const std::int32_t pitch = lerp(0x2aa, 0xe3, 0, 0x64, t);
  std::int32_t yaw = lerp(0x5c7, 0xa38, 0, 0x64, t);
  const std::int32_t distance = yaw < 0x801 ? lerp(base, base * 2, 0x5c7, 0x800, yaw)
                                            : lerp(base * 2, base, 0x800, 0xa38, yaw);
  if (f != 0) {
    yaw = -yaw;
  }
  yaw += figure.yaw;
  view_ = show::viewFromBone(cast.bonesOf(f, bones), pitch, yaw, distance);
  // STD_isPositionNearEntity: within 50 of where the run ends it strikes its pose.
  if (std::abs(figure.position.x - mark.x) <= 50 && std::abs(figure.position.z - mark.z) <= 50) {
    cast.play(f, cast.fighter(f).poseClip.value_or(IntroStanceClip));
    timer_ = -1;
    return;
  }
  ++timer_;
}

void IntroChase::tick(IntroCast& cast, std::size_t f, const std::optional<ShowBones>& bones) {
  // STD_tickCameraChase: nothing until the name is in (its timer 20), nothing once over (-1).
  if (timer_ < 0x14) {
    return;
  }
  if (timer_ == 0x14) {
    cast.play(f, IntroRunClip);
  }
  if (phase_ == 0 && follow(cast, f, bones)) {
    return;
  }
  closeIn(cast, f, bones);
}

void IntroChase::lookAtFeet(const IntroCast& cast, std::size_t f,
                            const std::optional<ShowBones>& bones) {
  if (phase_ == 0 && timer_ >= 0) {
    const ShowBones at = cast.bonesOf(f, bones);
    view_.target = {at.root[0], -(cast.fighter(f).body.height * 2) / 3, at.root[2]};
  }
}

void IntroChase::cut(IntroCast& cast, std::size_t f) {
  if (timer_ != -1) {
    cast.putOnMark(f);
    cast.play(f, IntroStanceClip);
    timer_ = -1;
  }
}

} // namespace dwe::game::tournament
