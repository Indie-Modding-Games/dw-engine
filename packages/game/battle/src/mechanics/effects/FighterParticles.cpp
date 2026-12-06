#include <FighterParticles.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace dwe::game::battle {

namespace {

// libc rand(): 15 bits.
constexpr std::uint32_t RandMask = 0x7FFF;
// tickEntityParticleFX: every 4th frame a particle moves to another node and takes one of the 9
// looks (ENTITY_PARTICLE_FX_MODES).
constexpr std::int32_t NodeEvery = 4;
constexpr std::int32_t Looks = 9;

std::int32_t rand(ruleset::Random& random) {
  return static_cast<std::int32_t>(random.next() & RandMask);
}

} // namespace

std::optional<FighterParticles::Particle>*
FighterParticles::add(ruleset::Random& random, FighterId fighter, std::int32_t timer) {
  const auto free = std::ranges::find_if(
      particles_, [](const std::optional<Particle>& slot) { return !slot.has_value(); });
  if (free == particles_.end()) {
    return nullptr;
  }
  *free =
      Particle{.fighter = fighter, .timer = timer, .node = rollNode(random, fighter), .look = 0};
  return &*free;
}

void FighterParticles::tick(ruleset::Random& random, std::optional<Particle>& slot) const {
  Particle& particle = *slot;
  if (particle.timer <= 0) {
    slot.reset();
    return;
  }
  if (particle.timer % NodeEvery == 0) {
    particle.node = rollNode(random, particle.fighter);
    particle.look = rand(random) % Looks;
  }
  --particle.timer;
}

void FighterParticles::tick(ruleset::Random& random) {
  for (std::optional<Particle>& slot : particles_) {
    if (slot) {
      tick(random, slot);
    }
  }
}

std::size_t FighterParticles::count() const {
  return static_cast<std::size_t>(std::ranges::count_if(
      particles_, [](const std::optional<Particle>& slot) { return slot.has_value(); }));
}

std::int32_t FighterParticles::rollNode(ruleset::Random& random, FighterId fighter) const {
  const std::int32_t roll = rand(random);
  const std::int32_t nodes = fighter < nodeCounts_.size() ? nodeCounts_[fighter] : 0;
  // A species with a single node never comes here in the original; it would divide by 0.
  return nodes > 1 ? (roll % (nodes - 1)) + 1 : 0;
}

} // namespace dwe::game::battle
