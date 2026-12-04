#include "field/battle/FieldTechniques.hpp"

#include "field/scene/FieldParts.hpp"

namespace dwe::app {

FieldTechniques::FieldTechniques(FieldCore& core, FieldCast& /*cast*/, FieldParts& parts)
    : effectSheets{core}, effectModels{core},
      techniqueEffects{core, parts.techniques.effectSheets, parts.techniques.effectModels,
                       parts.techniques.techniqueEffectsState},
      effectPrims{core, parts.techniques.techniqueEffectsState} {}

} // namespace dwe::app
