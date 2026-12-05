#pragma once

#include <BattleState.hpp>
#include <RulesetRandom.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace dwe::game::battle {

// The small particles a hit's spark leaves on the fighter's nodes (efe.c: addEntityParticleFX,
// tickEntityParticleFX, renderEntityParticleFX), in the original's pool ENTITY_PARTICLE_FX_DATA.
class FighterParticles {
public:
  // A particle on a fighter's node (efe.c: EntityParticleFX): it moves to another node every
  // 4th frame and takes another look (ENTITY_PARTICLE_FX_MODES) then; its picture steps with the
  // timer.
  struct Particle {
    FighterId fighter = 0;
    std::int32_t timer = 0;
    std::int32_t node = 0;
    std::int32_t look = 0;
  };

  static constexpr std::size_t Slots = 20;

  // The fighters' node counts (DIGIMON_DATA boneCount), by battle id: a particle sits on one of
  // the nodes after the first.
  void setNodeCounts(std::vector<std::int32_t> counts) { nodeCounts_ = std::move(counts); }
  // addEntityParticleFX: a particle on a node of the fighter, one draw for the node; the slot it
  // took, none when all 20 are taken (then nothing is drawn).
  std::optional<Particle>* add(ruleset::Random& random, FighterId fighter, std::int32_t timer);
  // tickEntityParticleFX: one frame of a particle.
  void tick(ruleset::Random& random, std::optional<Particle>& slot) const;
  // One frame of them all.
  void tick(ruleset::Random& random);
  void clear() { particles_.fill(std::nullopt); }

  [[nodiscard]] std::span<const std::optional<Particle>> slots() const { return particles_; }
  // How many are alive.
  [[nodiscard]] std::size_t count() const;

private:
  // rand() % (boneCount - 1) + 1: the original's node roll.
  [[nodiscard]] std::int32_t rollNode(ruleset::Random& random, FighterId fighter) const;

  std::vector<std::int32_t> nodeCounts_;
  // Every slot starts free, as efe.c: initializeEntityParticleFX leaves them (timer -1).
  std::array<std::optional<Particle>, Slots> particles_;
};

} // namespace dwe::game::battle
