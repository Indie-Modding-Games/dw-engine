#pragma once

#include "field/light/CharacterShadows.hpp"
#include "field/light/FieldGraphics.hpp"
#include "field/light/TimeOfDayLight.hpp"
#include "field/weather/FieldMistLayer.hpp"
#include "field/weather/FieldSeasons.hpp"
#include "field/weather/FieldWeather.hpp"

namespace dwe::app {

struct FieldCore;
struct FieldCast;
struct FieldParts;

struct FieldLook {
  FieldLook(FieldCore& core, FieldCast& cast, FieldParts& parts);
  TimeOfDayLightState timeOfDayLightState;
  FieldGraphicsState graphicsState;
  FieldWeatherState weatherState;
  FieldSeasonsState seasonsState;
  FieldMistLayerState mistLayerState;
  TimeOfDayLight timeOfDayLight;
  FieldGraphics graphics;
  CharacterShadows characterShadows;
  FieldWeather weather;
  FieldSeasons seasons;
  FieldMistLayer mistLayer;
};

} // namespace dwe::app
