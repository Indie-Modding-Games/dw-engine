#include <StatusVisuals.hpp>

#include <cstdint>
#include <span>

namespace dwe::game::battle {

// btl.c: loadBattleData: the item glows, the trails, the rings' sparks and the aura's sparks, in
// that order.
StatusVisuals::StatusVisuals(std::uint64_t seed) : ownRolls_(seed) {
  rollItems(ownRolls_);
  rollTrails(ownRolls_);
  rollSparks(ownRolls_);
}

void StatusVisuals::tick(ruleset::Random& random, std::span<const Fighter> fighters) {
  StatusMarks::tick(random);
  ++frames_;
  StatusAuras::tick(random);
  StatusBuffs::tick(fighters);
}

void StatusVisuals::clear() {
  StatusMarks::clear();
  StatusAuras::clear();
  StatusBuffs::clear();
}

} // namespace dwe::game::battle
