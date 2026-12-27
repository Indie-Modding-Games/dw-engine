#pragma once

#include "map/FieldProps.hpp"
#include "map/FieldSigns.hpp"
#include "map/MapEntry.hpp"
#include "map/MapObjectModels.hpp"
#include "map/MapPreviewer.hpp"
#include "map/ToiletBooths.hpp"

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
  ToiletBooths booths;
};

} // namespace dwe::app
