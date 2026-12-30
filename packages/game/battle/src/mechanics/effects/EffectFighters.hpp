#pragma once

#include <BattleState.hpp>
#include <EffectBodies.hpp>
#include <EffectGeometry.hpp>

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace dwe::game::battle {

// The fighters as the effects read them (EffectBodies), or none before the battle gives them.
class EffectFighters {
public:
  void set(const EffectBodies& bodies) { bodies_ = &bodies; }
  [[nodiscard]] std::optional<EffectBody> body(std::optional<FighterId> fighter) const;
  // The fighter's node, or for a fighter the app does not draw its place on the ground.
  [[nodiscard]] std::optional<EffectMatrix> node(std::optional<FighterId> fighter,
                                                 std::int32_t index) const;
  // The node the app draws, nothing for a fighter it does not.
  [[nodiscard]] std::optional<EffectMatrix> drawnNode(FighterId fighter, std::int32_t index) const;
  [[nodiscard]] std::optional<std::int32_t> radiusOf(std::string_view species) const;
  // In the original's entity order.
  [[nodiscard]] std::vector<FighterId> all() const;

private:
  const EffectBodies* bodies_ = nullptr;
};

} // namespace dwe::game::battle
