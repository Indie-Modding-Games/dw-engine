#pragma once

#include "light/CharacterShadows.hpp"
#include "light/FieldGraphics.hpp"
#include "light/TimeOfDayLight.hpp"
#include "weather/FieldMistLayer.hpp"
#include "weather/FieldSeasons.hpp"
#include "weather/FieldWeather.hpp"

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
