#pragma once

#include <CoreYaml.hpp>
#include <YamlReader.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace dwe::assets {

// A point of a model: a joint (0 the fighter's own place) and an offset in that joint's space.
struct EffectPoint {
  std::int16_t bone = 0;
  std::array<std::int16_t, 3> offset{};

  bool operator==(const EffectPoint&) const = default;
};

// Where a point of the species the effects are borrowed from goes on this species' model.
struct EffectPointMove {
  std::int16_t bone = 0;
  // Only the points of the joint with this offset; every one when there is none.
  std::optional<std::array<std::int16_t, 3>> offset{};
  EffectPoint to{};

  bool operator==(const EffectPointMove&) const = default;
};

// Where the techniques' effects start on a species their bone lists do not name. All of it is
// optional: without any, the effects start at the point the battle picks.
struct SpeciesEffects {
  // The species whose points it borrows.
  std::string like{};
  std::vector<EffectPointMove> origins{};
  // Where an effect that starts on a joint starts when nothing else says.
  std::optional<EffectPoint> origin{};
  // Whether the effects that start on the fighter's place start at `origin` too.
  bool always = false;

  bool operator==(const SpeciesEffects&) const = default;
};

// The `effects` of a species, and the node that reads back as them.
SpeciesEffects readSpeciesEffects(YamlReader& reader, const core::YamlNode& node);
core::YamlNode speciesEffectsNode(const SpeciesEffects& effects);

} // namespace dwe::assets
