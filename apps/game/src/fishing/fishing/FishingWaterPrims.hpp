#pragma once

#include <dwe/assets/item_table.hpp>
#include <dwe/game/fishing/fishing.hpp>
#include <dwe/session/fishing_adapter.hpp>

#include "field/FieldFeature.hpp"

namespace dwe::app {

// FISH_scrollViewToTarget's view: the camera follows the fishing's centre while it has one.
void showFishingCamera(FieldFeature& scene, const game::fishing::Fishing& water);
// FISH_renderFishingWorld: the line, the sea serpent, the fish, the ripples and markers, the rod
// and the bait, as the scene's minigame prims; nothing while the fishing is off on the map.
void showFishingWater(FieldFeature& scene, const session::FishingAdapter& fishing,
                      const assets::ItemTable& items);

} // namespace dwe::app
