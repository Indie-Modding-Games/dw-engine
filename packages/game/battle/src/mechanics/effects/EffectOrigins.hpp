#pragma once

#include <EffectBodies.hpp>
#include <EffectScript.hpp>

#include <cstdint>
#include <optional>
#include <span>

#include "mechanics/effects/EffectFighters.hpp"

namespace dwe::game::battle {

// Where an effect with this bone list starts on `body` (BTL_checkTechCompatibility): the list's
// entry for its species. A species a pack adds always has a point: the entry of the species it
// borrows from, moved onto its model; else, in a list that starts mostly on the fighter's place,
// the entry of the species closest in radius; else its own point, or one before its chest. Nothing
// for a base species the list lacks.
[[nodiscard]] std::optional<assets::EffectBoneOffset>
effectOriginOf(std::span<const assets::EffectBoneOffset> entries, const EffectBody& body,
               const EffectFighters& fighters);

} // namespace dwe::game::battle
