#pragma once

#include "field/battle/EffectModels.hpp"
#include "field/battle/EffectPrims.hpp"
#include "field/battle/EffectSheets.hpp"
#include "field/battle/TechniqueEffects.hpp"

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
