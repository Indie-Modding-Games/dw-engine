#include "field/light/FieldLook.hpp"

#include "field/scene/FieldParts.hpp"

namespace dwe::app {

FieldLook::FieldLook(FieldCore& core, FieldCast& cast, FieldParts& parts)
    : timeOfDayLight{core,
                     parts.look.weather,
                     parts.look.seasons,
                     parts.look.weatherState,
                     parts.look.seasonsState,
                     parts.look.timeOfDayLightState},
      graphics{core, parts.look.timeOfDayLightState, parts.look.graphicsState},
      characterShadows{core,
                       cast,
                       parts.actors.actorPoses,
                       parts.overlays.itemSprites,
                       parts.look.timeOfDayLightState,
                       parts.look.graphicsState},
      weather{core,
              parts.look.seasons,
              parts.look.timeOfDayLightState,
              parts.look.seasonsState,
              parts.look.mistLayerState,
              parts.look.weatherState},
      seasons{parts.look.weather, parts.look.weatherState, parts.look.seasonsState},
      mistLayer{core, parts.look.mistLayerState} {}

} // namespace dwe::app
