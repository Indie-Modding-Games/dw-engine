#pragma once

#include "battle/EffectModels.hpp"
#include "battle/EffectPrims.hpp"
#include "battle/EffectSheets.hpp"
#include "battle/TechniqueEffects.hpp"

namespace dwe::app {

struct FieldCore;
struct FieldCast;
struct FieldParts;

struct FieldTechniques {
  FieldTechniques(FieldCore& core, FieldCast& cast, FieldParts& parts);
  TechniqueEffectsState techniqueEffectsState;
  EffectSheets effectSheets;
  EffectModels effectModels;
  TechniqueEffects techniqueEffects;
  EffectPrims effectPrims;
};

} // namespace dwe::app
