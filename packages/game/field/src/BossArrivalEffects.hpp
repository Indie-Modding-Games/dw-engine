#pragma once

#include <glm/glm.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

// The rings, the light squares and the flashes of the final boss's arrival (eab.c, efe.c), in the
// original's object slots.
namespace dwe::game::field {

// The original's lerp (effect_common.c), with its wrap-around past t1.
[[nodiscard]] std::int32_t effectLerp(std::int32_t start, std::int32_t end, std::int32_t t0,
                                      std::int32_t t1, std::int32_t t);
// math.c: _sin: 512 a turn, 4096 for 1.
[[nodiscard]] std::int32_t sin512(std::int32_t angle);

// Which of the two ring kinds a slot holds (EAB_addBuildupRing, EAB_addSpawnRing).
enum class BossRingKind : std::uint8_t { Buildup, Spawn };

struct BossRing {
  BossRingKind kind = BossRingKind::Buildup;
  // Frames since it was added (EabModelFX.timer).
  std::int32_t timer = 0;
};

// The ring's size, 4096 for the model's own: x and z share one (EAB_renderBuildupRing,
// EAB_renderSpawnRing).
struct BossRingScale {
  std::int32_t across = 0;
  std::int32_t high = 0;
};
[[nodiscard]] BossRingScale bossRingScale(const BossRing& ring);

// EAB_addParticle: a square of four lines round the point where the boss stood when it was added,
// growing and fading to black over its life.
struct BossParticle {
  glm::vec3 point{0.0F};
  std::array<std::int32_t, 3> rgb{};
  std::int32_t timer = 0;
};
// EAB_renderParticle: half the square's side, in the original's units.
[[nodiscard]] std::int32_t bossParticleHalfSide(const BossParticle& particle);
// Its colour this frame, each channel 0 to 255.
[[nodiscard]] std::array<std::int32_t, 3> bossParticleColour(const BossParticle& particle);

// One of the nine dark flashes EAB_tick starts on the arrival's first frame (efe.c: EFECreateFlash
// in mode 0x20: the glow's first half, subtracted from the screen): at `point` in the original's
// axes (y down), sorted at ordering-table entry BossFlashOrder, its scale growing from 0 to
// `scaleTo` and its grey from 0x14 to 0xff over BossFlashFrames frames (tickEFEFlash counts
// `progress` up and takes it away there).
struct BossFlash {
  glm::ivec3 point{0};
  std::int32_t scaleTo = 0;
  std::int32_t progress = 0;
};
inline constexpr std::int32_t BossFlashMode = 0x20;
inline constexpr std::int32_t BossFlashOrder = 0x22;
inline constexpr std::int32_t BossFlashFrames = 0x32;
inline constexpr std::int32_t BossFlashGreyFrom = 0x14;
inline constexpr std::int32_t BossFlashGreyTo = 0xff;

// EAB_addBuildupRing and EAB_addSpawnRing look at 3 slots; EAB_addParticle at 100.
inline constexpr std::size_t BossRingSlots = 3;
inline constexpr std::size_t BossParticleSlots = 100;

// The arrival's effects; within a frame the rings run before the particles, as in the original's
// object table.
class BossArrivalEffects {
public:
  void addRing(BossRingKind kind);
  // EAB_addParticle when a slot is free; the newest particle either way.
  BossParticle& addParticle(glm::vec3 point);
  // EAB_initializeRings and EAB_initializeParticles: every slot free.
  void clearRings() { rings_ = {}; }
  void clearParticles() { particles_.clear(); }
  // EAB_tick: nine flashes (EFECreateFlash(0x20, place, 0x22, 0x32, 0, scale, grey 0x14, white)).
  void startFlashes();
  // One frame of the rings, the particles and the flashes.
  void tick();

  [[nodiscard]] const std::array<std::optional<BossRing>, BossRingSlots>& rings() const {
    return rings_;
  }
  [[nodiscard]] const std::vector<BossParticle>& particles() const { return particles_; }
  // The arrival's flashes still alive.
  [[nodiscard]] const std::vector<BossFlash>& flashes() const { return flashes_; }

private:
  std::array<std::optional<BossRing>, BossRingSlots> rings_{};
  std::vector<BossParticle> particles_;
  std::vector<BossFlash> flashes_;
};

} // namespace dwe::game::field
