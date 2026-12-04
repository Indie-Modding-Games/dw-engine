#include "field/effects/FieldOverlays.hpp"

#include "field/scene/FieldParts.hpp"

namespace dwe::app {

FieldOverlays::FieldOverlays(FieldCore& core, FieldCast& cast, FieldParts& parts)
    : fx{core,
         cast,
         parts.actors.actorPoses,
         parts.overlays.sceneImages,
         parts.view.camera,
         parts.battle.battleVisualsState,
         parts.overlays.fxState},
      sceneImages{core, cast, parts.actors.actorPoses, parts.actors.speciesModelsState},
      itemSprites{core,
                  parts.actors.actorPoses,
                  parts.techniques.techniqueEffects,
                  parts.battle.statusBillboards,
                  parts.battle.battleVisualModels,
                  parts.overlays.itemSpritesState},
      storyOverlay{core, parts.overlays.sceneImages, parts.overlays.storyOverlayState} {}

} // namespace dwe::app
