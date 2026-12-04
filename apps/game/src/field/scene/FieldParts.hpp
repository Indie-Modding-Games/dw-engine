#pragma once

#include "field/actors/FieldActors.hpp"
#include "field/battle/FieldBattle.hpp"
#include "field/battle/FieldTechniques.hpp"
#include "field/camera/FieldView.hpp"
#include "field/coop/FieldCoop.hpp"
#include "field/effects/FieldOverlays.hpp"
#include "field/light/FieldLook.hpp"
#include "field/map/FieldMaps.hpp"
#include "field/scene/FieldAdapters.hpp"
#include "field/scene/FieldQueriesView.hpp"

namespace dwe::app {

// The field's parts by what they do: its characters, the co-op bodies, the battle's fighters and
// techniques, its light and weather, what is drawn over it, the maps and the view; and the ports
// the other features use.
struct FieldParts {
  FieldParts(FieldCore& core, FieldCast& cast);
  FieldActors actors;
  FieldCoop coop;
  FieldBattle battle;
  FieldTechniques techniques;
  FieldLook look;
  FieldOverlays overlays;
  FieldMaps maps;
  FieldView view;
  FieldQueriesView queries;
  FieldActorsAdapter actorsPort;
  FieldWarpsAdapter warps;
};

} // namespace dwe::app
