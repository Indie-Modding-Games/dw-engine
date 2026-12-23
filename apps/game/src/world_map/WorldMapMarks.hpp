#pragma once

#include <ScreenSettings.hpp>

#include "world_map/WorldMapLabels.hpp"
#include "world_map/WorldMapScene.hpp"

namespace dwe::app {

// What stands at each point of the map and moves with it: names, services, players, the goal and
// the plate of the pointed point. Its places are from the chart's corner (world_map.pan_x).
class WorldMapMarks {
public:
  [[nodiscard]] screens::ScreenSettings settings(const WorldMapScene& scene);

private:
  WorldMapLabels labels_;
};

} // namespace dwe::app
