#pragma once

#include <BossArrivalEffects.hpp>

#include <glm/glm.hpp>

#include <cstdint>
#include <optional>

// The final boss's arrival on Mt. Infinity's top (the EAB overlay, eab.c), counted in frames of the
// original. Story routine 40 (EAB_startBuildup) takes the boss off the map and starts the charge:
// a ring of ETCHI\BOSS_EFE rises round where it stands every 6 frames. The partner's routine 8
// (tamer.c: tamerTickMachinedramonSpawn, EAB_tick) then plays the arrival: the screen goes black,
// the boss shows alone on black with the camera going round it, rings and light squares spread
// from its feet, and after 340 frames everything comes back and the script goes on.
//
// The rings and the particles share their slots as the original's objects do; within a frame they
// run in the order of its object table: the charge, the arrival, the rings, the particles.
namespace dwe::game::field {

// What a step asks of the boss and of the sounds. Sounds are in slot 8 (the map's bank, the boss
// bank routine 51 loaded).
struct BossArrivalCues {
  // startAnimation on the boss.
  std::optional<std::int32_t> animation;
  // stopSound: the sounds playing stop (the charge's hum, the arrival's roar).
  bool stopSounds = false;
  // playSound2(8, n), a sound held to be stopped; playSound(8, n).
  std::optional<std::int32_t> heldSound;
  std::optional<std::int32_t> sound;
  // The slot the boss's own sounds (its clips' bank 4) play from from now on.
  std::optional<std::int32_t> bossSoundSlot;
};

// The camera of the arrival (EAB_calculateCameraOrbit): it looks at the boss's root bone 100 up,
// from `distance` away at `angle` (4096 a turn) plus the boss's facing, raised by `height`.
struct BossOrbit {
  std::int32_t angle = 0;
  std::int32_t distance = 0;
  std::int32_t height = 0;
};

// ENTITY1_WIREFRAME_TOTAL: 16 shares of 16 drawn solid, none as a wireframe.
inline constexpr std::int32_t BossSolidShares = 16;

// What the arrival shows this frame.
struct BossArrivalView {
  // The boss is off the map (isOnMap = 0) from routine 40 until the arrival's frame 50.
  bool bossHidden = false;
  // Frames 50 to 319: the map and every other character are not drawn (setMapLayerEnabled(0),
  // EAB_setEntitiesVisible(0)): the boss alone on black.
  bool othersHidden = false;
  // EAB_renderFlash: how much is subtracted from the whole screen this frame, 0 to 255 (255 from
  // frame 45, back to 0 by frame 83); nothing when it does not draw.
  std::optional<std::int32_t> blackout;
  // The arrival's camera this frame (frames 50 to 318); nothing leaves the field's.
  std::optional<BossOrbit> orbit;
  // How many of 16 shares of the boss are drawn solid (renderWireframed draws the rest as lines).
  std::int32_t solidShares = BossSolidShares;
};

class BossArrival {
public:
  // Story routine 40: EAB_startBuildup. Takes the boss off the map and starts the charge.
  BossArrivalCues startBuildup();
  // The partner's routine 8: EAB_tick(entity, 0). The first frame of the arrival is the next one.
  BossArrivalCues startArrival();
  // One frame of the original: `bossPoint` is where the boss stands (its posData location);
  // `finishedAnimation` the animation the boss plays when it reached its last frame (animFrame ==
  // frameCount), if it did.
  BossArrivalCues frame(glm::vec3 bossPoint,
                        std::optional<std::int32_t> finishedAnimation = std::nullopt);
  // A map change takes everything away.
  void clear() { *this = BossArrival{}; }

  [[nodiscard]] bool charging() const { return charging_; }
  [[nodiscard]] bool arriving() const { return arrivalFrame_.has_value(); }
  // The arrival ran its 340 frames: the script's wait is over (SOME_SCRIPT_SYNC_BIT).
  [[nodiscard]] bool arrivalOver() const { return arrivalOver_; }
  // The arrival's frame (EabState.frame), when it runs.
  [[nodiscard]] std::optional<std::int32_t> arrivalFrame() const { return arrivalFrame_; }
  [[nodiscard]] const BossArrivalView& view() const { return view_; }
  [[nodiscard]] const BossArrivalEffects& effects() const { return effects_; }

private:
  void tickBuildup();
  void tickArrival(glm::vec3 bossPoint, std::optional<std::int32_t> finishedAnimation,
                   BossArrivalCues& cues);
  void orbitAt(std::int32_t frame);

  bool charging_ = false;
  // MAIN_D_801353F0.frame: the charge's frame, 0 to 17.
  std::int32_t buildupFrame_ = 0;
  std::optional<std::int32_t> arrivalFrame_;
  std::int32_t phase_ = 0;
  bool arrivalOver_ = false;
  BossArrivalView view_;
  BossArrivalEffects effects_;
};

} // namespace dwe::game::field
