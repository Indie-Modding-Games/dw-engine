#include "map/FieldMaps.hpp"

#include <FieldParts.hpp>

#include "scene/FieldCore.hpp"

namespace dwe::app {

FieldMaps::FieldMaps(FieldCore& core, FieldCast& cast, FieldParts& parts)
    : signsState{*core.files}, mapEntry{core,
                                        parts.actors.spriteStandIns,
                                        parts.look.timeOfDayLight,
                                        parts.look.weather,
                                        parts.look.mistLayer,
                                        parts.maps.signs,
                                        parts.maps.mapObjectModels,
                                        parts.queries,
                                        parts.actors.speciesModelsState,
                                        parts.look.graphicsState,
                                        parts.overlays.fxState,
                                        parts.overlays.storyOverlayState,
                                        parts.view.cameraState},
      mapPreviewer{core, parts.maps.mapEntry}, signs{core, parts.maps.signsState},
      mapObjectModels{core, parts.look.timeOfDayLight}, props{core, parts.look.timeOfDayLight},
      booths{core, cast, parts.actors.speciesModelsState, parts.maps.props} {}

} // namespace dwe::app
