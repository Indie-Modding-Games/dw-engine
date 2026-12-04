#include "field/coop/FieldCoop.hpp"

#include "field/scene/FieldParts.hpp"

namespace dwe::app {

FieldCoop::FieldCoop(FieldCore& core, FieldCast& cast, FieldParts& parts)
    : coopBodies{core, cast, parts.actors.speciesModels, parts.actors.speciesModelsState},
      coopViews{core, cast, parts.actors.actorPoses, parts.view.camera} {}

} // namespace dwe::app
