#include <BossArrival.hpp>
#include <CoreLog.hpp>
#include <CoreOriginalMath.hpp>

namespace dwe::game::field {

namespace {

constexpr std::int32_t ArrivalOne = 4096;
constexpr std::int32_t ArrivalQuarterTurn512 = 0x80;

// eab.c: EAB_tickBuildup counts 0 to 17 and adds a ring every 6.
constexpr std::int32_t BuildupCycle = 18;
constexpr std::int32_t BuildupRingEvery = 6;

// EAB_tickSpawn's frames.
constexpr std::int32_t BlackFrom = 0x2d;
constexpr std::int32_t RiseFrame = 0x32;
constexpr std::int32_t FadeBackUntil = 0x53;
constexpr std::int32_t LoopAnimationFrame = 0xd2;
constexpr std::int32_t TurnUntil = 0x123;
constexpr std::int32_t ViewBackFrame = 0x13f;
constexpr std::int32_t SettleFrame = 0x140;
constexpr std::int32_t LastRingFrame = 0x14a;
constexpr std::int32_t EndFrame = 0x154;
// The boss's animations: it rises (0x21) and roars in a loop (0x33).
constexpr std::int32_t RiseAnimation = 0x21;
constexpr std::int32_t RoarAnimation = 0x33;
// The sounds of slot 8: the charge's hum, the call, the rise and the landing.
constexpr std::int32_t HumSound = 0;
constexpr std::int32_t CallSound = 1;
constexpr std::int32_t RiseSound = 2;
constexpr std::int32_t LandSound = 3;
// eab.c: EAB_tickSpawn sets the boss's stats.current.vabId to 5: its clips' own sounds play from
// slot 5, the bank routine 51 loaded.
constexpr std::int32_t BossOwnSlot = 5;
constexpr std::int32_t BlackLevel = 0xff;
// EAB_D_8006179C: the particles' strength by frame within 18; 0 adds none.
constexpr std::array<std::int32_t, 18> ParticleStrength{1, 2, 3, 4, 5, 4, 3, 2, 1,
                                                        0, 0, 0, 0, 0, 0, 0, 0, 0};
// EAB_tickSpawn's camera.
constexpr std::int32_t OrbitAngleFrom = 0x71c;
constexpr std::int32_t OrbitAngleTo = 0x171c;
constexpr std::int32_t OrbitDistanceFrom = 0xdac;
constexpr std::int32_t OrbitDistanceTo = 0xbb8;
constexpr std::int32_t OrbitHeightFrom = 0x258;
constexpr std::int32_t OrbitHeightTo = 0x32;

} // namespace

BossArrivalCues BossArrival::startBuildup() {
  core::logDebug("[port:story] EAB_startBuildup (eab.c:649): the boss leaves the map, the charge "
                 "starts");
  // EAB_initializeRings frees every slot.
  effects_.clearRings();
  charging_ = true;
  buildupFrame_ = 0;
  view_.bossHidden = true;
  BossArrivalCues cues;
  cues.heldSound = HumSound;
  return cues;
}

BossArrivalCues BossArrival::startArrival() {
  core::logDebug("[port:story] EAB_tick (eab.c:670): the boss's arrival starts");
  arrivalFrame_ = 0;
  phase_ = 0;
  arrivalOver_ = false;
  // eab.c: EAB_initializeParticles: no particle left from an earlier arrival.
  effects_.clearParticles();
  effects_.startFlashes();
  BossArrivalCues cues;
  cues.sound = CallSound;
  return cues;
}

BossArrivalCues BossArrival::frame(glm::vec3 bossPoint,
                                   std::optional<std::int32_t> finishedAnimation) {
  BossArrivalCues cues;
  view_.blackout.reset();
  view_.orbit.reset();
  if (charging_) {
    tickBuildup();
  }
  if (arrivalFrame_) {
    tickArrival(bossPoint, finishedAnimation, cues);
  }
  effects_.tick();
  return cues;
}

void BossArrival::tickBuildup() {
  buildupFrame_ = (buildupFrame_ + 1) % BuildupCycle;
  if (buildupFrame_ % BuildupRingEvery == 0) {
    effects_.addRing(BossRingKind::Buildup);
  }
}

void BossArrival::tickArrival(glm::vec3 bossPoint, std::optional<std::int32_t> finishedAnimation,
                              BossArrivalCues& cues) {
  const std::int32_t frame = ++*arrivalFrame_;
  // The roar starts again each time it reaches its last frame (a later start this frame wins).
  if (finishedAnimation == RoarAnimation) {
    cues.animation = RoarAnimation;
  }
  if (phase_ == 0) {
    if (frame >= BlackFrom) {
      view_.blackout = BlackLevel;
    }
    if (frame < RiseFrame) {
      return;
    }
    // The boss shows alone on black; the charge stops with its hum.
    phase_ = 1;
    view_.bossHidden = false;
    view_.othersHidden = true;
    charging_ = false;
    cues.animation = RiseAnimation;
    cues.stopSounds = true;
    cues.heldSound = RiseSound;
    cues.bossSoundSlot = BossOwnSlot;
  }
  if (phase_ == 1) {
    effects_.addRing(BossRingKind::Spawn);
    if (frame == LoopAnimationFrame) {
      cues.animation = RoarAnimation;
    }
    if (frame >= RiseFrame && frame < FadeBackUntil) {
      view_.blackout = effectLerp(BlackLevel, 0, RiseFrame, FadeBackUntil - 1, frame);
    }
    const std::int32_t strength =
        ParticleStrength.at(static_cast<std::size_t>(frame % BuildupCycle));
    if (strength != 0) {
      BossParticle& added = effects_.addParticle(bossPoint);
      const std::int32_t green = effectLerp(50, 0xe6, 1, 5, strength);
      const std::int32_t angle =
          effectLerp(0, ArrivalQuarterTurn512, RiseFrame, TurnUntil - 1, frame);
      // RGB8's green is a byte.
      added.rgb.at(1) = ((green * sin512(angle)) / ArrivalOne) & 0xFF;
    }
    if (frame >= RiseFrame && frame < TurnUntil) {
      const std::int32_t shares =
          effectLerp(ArrivalQuarterTurn512, 0, RiseFrame, TurnUntil - 1, frame);
      view_.solidShares = BossSolidShares - ((sin512(shares) * BossSolidShares) / ArrivalOne);
    }
    if (frame != ViewBackFrame) {
      orbitAt(frame);
    }
    if (frame < SettleFrame) {
      return;
    }
    // Everything comes back; the particles go and the landing sounds.
    phase_ = 2;
    effects_.clearParticles();
    view_.othersHidden = false;
    view_.orbit.reset();
    cues.stopSounds = true;
    cues.sound = LandSound;
    return;
  }
  if (frame < LastRingFrame) {
    effects_.addRing(BossRingKind::Spawn);
  }
  if (frame < EndFrame) {
    return;
  }
  core::logDebug("[port:story] EAB_tickSpawn (eab.c:349): the arrival ends on frame {}", frame);
  effects_.clearRings();
  arrivalFrame_.reset();
  arrivalOver_ = true;
}

void BossArrival::orbitAt(std::int32_t frame) {
  const std::int32_t angle =
      frame >= RiseFrame && frame < TurnUntil
          ? effectLerp(OrbitAngleFrom, OrbitAngleTo, RiseFrame, TurnUntil - 1, frame)
          : OrbitAngleTo;
  view_.orbit = BossOrbit{
      .angle = angle,
      .distance = effectLerp(OrbitDistanceFrom, OrbitDistanceTo, RiseFrame, SettleFrame, frame),
      .height = effectLerp(OrbitHeightFrom, OrbitHeightTo, RiseFrame, SettleFrame, frame)};
}

} // namespace dwe::game::field
