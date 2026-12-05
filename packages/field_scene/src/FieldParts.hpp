#pragma once

#include "actors/FieldActors.hpp"
#include "battle/FieldBattle.hpp"
#include "battle/FieldTechniques.hpp"
#include "camera/FieldView.hpp"
#include "coop/FieldCoop.hpp"
#include "effects/FieldOverlays.hpp"
#include "light/FieldLook.hpp"
#include "map/FieldMaps.hpp"
#include "scene/FieldAdapters.hpp"
#include "scene/FieldQueriesView.hpp"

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
