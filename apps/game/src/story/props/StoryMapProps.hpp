#pragma once

#include <SessionStoryProps.hpp>

#include <cstdint>
#include <optional>

namespace dwe::app {

class FieldFeature;

// The story's models on the map (map_object.c): the Drill Tunnel's dirt cart in front of the
// partner (renderDirtCartModel), the dirt pile, the boulder and Trash Mountain's giant poop
// (renderDirtPile, renderBoulder, renderTrainingPoop), the Angemon shrine's pedestal
// (renderAngemonPedestal), Toy Town's gearbox and boxes, opening the selected box's lid a step an
// original frame (renderGearbox, renderToyTownBoxes), and the ice sanctuary's teleport crystals
// (renderWarpCrystals).
class StoryMapProps {
public:
  // The scene must outlive this object.
  explicit StoryMapProps(FieldFeature& scene) : scene_(&scene) {}

  // Takes a request for one of the map's models; false when it is for something else.
  bool take(const session::StoryPropRequest& request);
  // Entering a map takes the cart, the pile, the boulder, the pedestal, the gearbox and the boxes
  // away (map_object.c: unloadMapParts).
  void clear();
  // Script 29's cells under the dirt pile open once the pile is too small to draw.
  void openPile();
  // The selected box's lid by the frame's time.
  void advance(double seconds);
  // Hands the scene this frame's models.
  void show();

private:
  FieldFeature* scene_;
  // What the story asked for on this map; nothing until it loads them.
  std::optional<std::int32_t> cartModel_;
  std::optional<std::int32_t> pileSize_;
  std::optional<session::BoulderShown> boulder_;
  std::optional<session::AngemonPedestalShown> pedestal_;
  bool gearbox_ = false;
  bool toyBoxes_ = false;
  // TOY_TOWN_SELECTED_BOX, BOX_LID_PROGRESS.big/.small and the time toward the lids' next frame.
  std::int32_t selectedBox_ = 0;
  std::int32_t bigLid_ = 0;
  std::int32_t smallLid_ = 0;
  double lidSeconds_ = 0.0;
};

} // namespace dwe::app
