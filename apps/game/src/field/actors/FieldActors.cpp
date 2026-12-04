#include "field/actors/FieldActors.hpp"

#include "field/scene/FieldParts.hpp"

namespace dwe::app {

FieldActors::FieldActors(FieldCore& core, FieldCast& cast, FieldParts& parts)
    : speciesModels{core,
                    cast,
                    parts.actors.partnerFollowLook,
                    parts.actors.actorPosesState,
                    parts.actors.partnerSceneClipState,
                    parts.actors.speciesModelsState},
      actorPoses{core, cast, parts.actors.actorPosesState},
      actorAnimation{core, cast, parts.actors.partnerFollowLook,
                     parts.actors.partnerFollowLookState},
      clipSounds{core, cast, parts.view.camera},
      partnerFollowLook{core, cast, parts.actors.partnerFollowLookState},
      partnerSceneClip{core, cast, parts.actors.partnerFollowLookState,
                       parts.actors.partnerSceneClipState},
      playerSceneClip{cast}, mapNpcActors{core,
                                          cast,
                                          parts.actors.speciesModels,
                                          parts.actors.actorPoses,
                                          parts.actors.actorAnimation,
                                          parts.actors.clipSounds,
                                          parts.look.timeOfDayLight},
      spriteStandIns{core, parts.actors.speciesModels, parts.actors.actorPoses,
                     parts.look.timeOfDayLight},
      actorFlames{core, cast} {}

} // namespace dwe::app
