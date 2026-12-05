#pragma once

#include <BattleState.hpp>
#include <RulesetRandom.hpp>
#include <StatusAuras.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace dwe::game::battle {

namespace status_pools {
inline constexpr std::size_t BuffTrailCount = 8;
} // namespace status_pools

// The stat disk's spinning disk with its trails and the cure's rings (battle_effect.c). The
// trails' directions are rolled once as the battle loads (rollTrails).
class StatusBuffs {
public:
  // BTL_addBuffDiskEffect: the disk (DEFEFF object 5) on the fighter's feet, growing, spinning and
  // shrinking over 0x43 frames, scale 4096 for 1.
  struct BuffDisk {
    FighterId fighter = 0;
    std::int32_t frame = 0;
    std::int32_t rotationY = 0;
    std::int32_t scaleXZ = 0;
    std::int32_t scaleY = 0;
    std::int32_t targetXZ = 0;
    std::int32_t targetY = 0;
  };
  // BTL_tickBuffTrails: a streak left at the fighter's feet every frame for 0x3B frames, 8 frames
  // each; its corners in the world (x and z the battle's, y up from the feet): the first two rise
  // 100 a frame, the last two 0x25.
  struct BuffTrail {
    std::int32_t life = -1;
    std::array<StatusVec3, 4> corners{};
  };
  struct BuffTrails {
    FighterId fighter = 0;
    std::int32_t frame = 0;
    std::array<BuffTrail, status_pools::BuffTrailCount> trails{};
  };
  // BTL_addBuffRingsEffect: five nested rings (DEFEFF objects 3, 0, 1, 2, 4) on the fighter's
  // second node for 0x39 frames, then 16 sparks in the cured status's colour for 8.
  static constexpr std::size_t BuffRingCount = 5;
  struct BuffRings {
    FighterId fighter = 0;
    std::int32_t frame = 0;
    std::int32_t kind = 0;
    std::int32_t scale = 0;
    std::int32_t target = 0;
    std::array<std::array<std::int32_t, 2>, BuffRingCount> rotations{};
  };
  // What a cure item cures, for the rings' colour (battle_main.c: BTL_healStatusEffect's kind).
  enum class CureKind : std::uint8_t { Poison = 0, Stun = 1, Confusion = 2, Flattening = 3 };

  static constexpr std::int32_t BuffRingsFrames = 0x41;
  static constexpr std::int32_t BuffRingsShownFrames = 0x39;

  // BTL_addBuffDiskEffect (with BTL_addBuffTrails): its one slot, if free.
  void addBuffDisk(FighterId fighter, const Fighter& body);
  // BTL_addBuffRingsEffect: its one slot, if free.
  void addBuffRings(FighterId fighter, const Fighter& body, CureKind kind);

  [[nodiscard]] const std::optional<BuffDisk>& buffDisk() const { return buffDisk_; }
  [[nodiscard]] const std::optional<BuffTrails>& buffTrails() const { return buffTrails_; }
  [[nodiscard]] const std::optional<BuffRings>& buffRings() const { return buffRings_; }
  // The colour of the cure's sparks by kind (BTL_BUFF_RING_COLOR_R, _G, _B).
  [[nodiscard]] static StatusVec3 ringColor(std::int32_t kind);

protected:
  // btl.c: loadBattleData: BTL_initializeBuffTrails.
  void rollTrails(ruleset::Random& random);
  // BTL_tickBuffDisk, BTL_tickBuffTrails (a new streak at the fighter's feet where it stands now)
  // and BTL_tickBuffRings.
  void tick(std::span<const Fighter> fighters);
  void clear();

private:
  std::optional<BuffDisk> buffDisk_;
  std::optional<BuffTrails> buffTrails_;
  std::optional<BuffRings> buffRings_;
  // BTL_BUFF_TRAIL_A_X/_Z and _B_X/_Z.
  std::array<std::array<std::int32_t, 4>, status_pools::BuffTrailCount> trailOffsets_{};
};

} // namespace dwe::game::battle
