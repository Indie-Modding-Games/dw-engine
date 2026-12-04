#include "field/battle/FieldBattle.hpp"

#include "field/scene/FieldParts.hpp"

namespace dwe::app {

FieldBattle::FieldBattle(FieldCore& core, FieldCast& cast, FieldParts& parts)
    : fighters{core,
               cast,
               parts.actors.clipSounds,
               parts.actors.mapNpcActors,
               parts.actors.speciesModelsState,
               parts.actors.partnerFollowLookState,
               parts.techniques.techniqueEffectsState,
               parts.battle.battleVisualsState,
               parts.overlays.itemSpritesState},
      stageFighters{core, cast, parts.actors.speciesModels},
      fighterViews{core,
                   cast,
                   parts.actors.actorPoses,
                   parts.battle.battleVisuals,
                   parts.view.camera,
                   parts.battle.battleVisualsState},
      battleVisuals{cast, parts.actors.actorPoses, parts.battle.battleVisualsState},
      statusBillboards{core, cast, parts.battle.battleVisuals, parts.battle.battleVisualsState},
      statusModels{core, parts.techniques.effectModels, parts.battle.battleVisuals,
                   parts.battle.battleVisualsState},
      battleVisualModels{core,
                         cast,
                         parts.actors.actorPoses,
                         parts.techniques.effectSheets,
                         parts.techniques.effectModels,
                         parts.battle.battleVisuals,
                         parts.battle.battleVisualsState},
      battleVisualPrims{core,
                        cast,
                        parts.actors.actorPoses,
                        parts.battle.battleVisuals,
                        parts.overlays.sceneImages,
                        parts.battle.battleVisualsState} {}

} // namespace dwe::app
