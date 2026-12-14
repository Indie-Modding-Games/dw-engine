#pragma once

#include <BattleState.hpp>
#include <RulesetRandom.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace dwe::game::battle {

// A point or direction of the world objects over the fighters, in the console's axes.
using StatusVec3 = std::array<std::int32_t, 3>;
// A triangle of a spark: the centre and two corners, 4096 for 1 (BTL_FINISHER_AURA_SPARKS,
// BTL_BUFF_RING_SPARKS), in the console's axes.
struct StatusSparkPair {
  StatusVec3 first{};
  StatusVec3 second{};
};

namespace status_pools {
inline constexpr std::size_t ItemParticleCount = 0x14;
inline constexpr std::size_t FinisherAuraSlots = 2;
inline constexpr std::size_t ItemBurstSlots = 4;
inline constexpr std::size_t FinisherSparkPairs = 10;
inline constexpr std::size_t RingSparkPairs = 16;
} // namespace status_pools

// The colour of a finisher aura: the original's grey, or the green of a wild evolution (an engine
// addition).
enum class AuraTint : std::uint8_t { Grey, Green };

// The finisher's aura and the burst of light of an item that reaches the partner (battle_effect.c),
// with the sparks of the aura and of the cure's rings. Their directions are rolled once as the
// battle loads (rollItems, rollSparks).
class StatusAuras {
public:
  // BTL_addFinisherAura: frame 0 to `duration`; the third object turns by a rand() each frame it
  // is drawn (BTL_renderFinisherAura: rot.vy = rand()).
  struct FinisherAura {
    FighterId fighter = 0;
    std::int32_t frame = 0;
    std::int32_t duration = 0;
    std::int32_t spin = 0;
    AuraTint tint = AuraTint::Grey;
  };
  // BTL_addItemParticles: 20 glows from over the fighter's head, in 1/16 units and the console's
  // axes from its feet where it stood (`origin`, the battle's x and z; the ground's height its).
  struct ItemParticle {
    std::int32_t life = 0;
    StatusVec3 position{};
    StatusVec3 velocity{};
    std::int32_t brightness = 0;
  };
  struct ItemBurst {
    FighterId fighter = 0;
    Point origin;
    std::int32_t timer = 0;
    std::array<ItemParticle, status_pools::ItemParticleCount> particles{};
  };

  static constexpr std::int32_t FinisherSparkFrames = 7;

  // BTL_addFinisherAura: in the first free of its two slots, or none.
  std::optional<std::size_t> addFinisherAura(FighterId fighter, std::int32_t duration,
                                             AuraTint tint = AuraTint::Grey);
  // BTL_removeFinisherAura.
  void removeFinisherAura(std::size_t slot);
  // BTL_addItemParticles: over the head of the fighter as it stands.
  void addItemParticles(FighterId fighter, const Fighter& body);

  [[nodiscard]] const std::array<std::optional<FinisherAura>, status_pools::FinisherAuraSlots>&
  finisherAuras() const {
    return finisherAuras_;
  }
  [[nodiscard]] const std::array<std::optional<ItemBurst>, status_pools::ItemBurstSlots>&
  itemBursts() const {
    return itemBursts_;
  }
  [[nodiscard]] const std::array<StatusSparkPair, status_pools::FinisherSparkPairs>&
  finisherSparks() const {
    return finisherSparks_;
  }
  [[nodiscard]] const std::array<StatusSparkPair, status_pools::RingSparkPairs>&
  ringSparks() const {
    return ringSparks_;
  }

protected:
  // btl.c: loadBattleData: BTL_initializeItemParticleVelocities.
  void rollItems(ruleset::Random& random);
  // BTL_initializeUnk2 (the rings' sparks), then BTL_initializeFinisherAuraModel.
  void rollSparks(ruleset::Random& random);
  // BTL_tickFinisherAura (BTL_renderFinisherAura then rolls the outer object's turn) and
  // BTL_tickItemParticles.
  void tick(ruleset::Random& random);
  void clear();

private:
  std::array<std::optional<FinisherAura>, status_pools::FinisherAuraSlots> finisherAuras_;
  std::array<std::optional<ItemBurst>, status_pools::ItemBurstSlots> itemBursts_;
  // BTL_ITEM_PARTICLE_VELOCITIES, BTL_ITEM_PARTICLE_DRAG (x and z), the sparks.
  std::array<StatusVec3, status_pools::ItemParticleCount> itemVelocities_{};
  std::array<std::array<std::int32_t, 2>, status_pools::ItemParticleCount> itemDrag_{};
  std::array<StatusSparkPair, status_pools::FinisherSparkPairs> finisherSparks_{};
  std::array<StatusSparkPair, status_pools::RingSparkPairs> ringSparks_{};
};

} // namespace dwe::game::battle
