#include "mechanics/effects/EffectFighters.hpp"

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace dwe::game::battle {

std::optional<EffectBody> EffectFighters::body(std::optional<FighterId> fighter) const {
  if (bodies_ == nullptr || !fighter) {
    return std::nullopt;
  }
  return bodies_->body(*fighter);
}

std::optional<EffectMatrix> EffectFighters::node(std::optional<FighterId> fighter,
                                                 std::int32_t index) const {
  if (bodies_ == nullptr || !fighter) {
    return std::nullopt;
  }
  if (std::optional<EffectMatrix> node = bodies_->node(*fighter, index)) {
    return node;
  }
  const std::optional<EffectBody> found = bodies_->body(*fighter);
  if (!found) {
    return std::nullopt;
  }
  EffectMatrix place;
  place.t = found->location;
  return place;
}

std::optional<EffectMatrix> EffectFighters::drawnNode(FighterId fighter, std::int32_t index) const {
  if (bodies_ == nullptr) {
    return std::nullopt;
  }
  return bodies_->node(fighter, index);
}

std::optional<std::int32_t> EffectFighters::radiusOf(std::string_view species) const {
  return bodies_ != nullptr ? bodies_->radiusOf(species) : std::nullopt;
}

std::vector<FighterId> EffectFighters::all() const {
  return bodies_ != nullptr ? bodies_->fighters() : std::vector<FighterId>{};
}

} // namespace dwe::game::battle
