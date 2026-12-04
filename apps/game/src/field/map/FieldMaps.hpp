#pragma once

#include "field/map/FieldProps.hpp"
#include "field/map/FieldSigns.hpp"
#include "field/map/MapEntry.hpp"
#include "field/map/MapObjectModels.hpp"
#include "field/map/MapPreviewer.hpp"

namespace dwe::app {

struct FieldCore;
struct FieldCast;
struct FieldParts;

struct FieldMaps {
  FieldMaps(FieldCore& core, FieldCast& cast, FieldParts& parts);
  FieldSignsState signsState;
  MapEntry mapEntry;
  MapPreviewer mapPreviewer;
  FieldSigns signs;
  MapObjectModels mapObjectModels;
  FieldProps props;
};

} // namespace dwe::app
