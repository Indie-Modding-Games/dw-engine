#pragma once

#include <BattleRules.hpp>
#include <SessionStoryProps.hpp>

#include "mood_bubble.hpp"

namespace dwe::assets {
struct DigimonTable;
} // namespace dwe::assets

namespace dwe::app {

class FieldFeature;

// The shop rival's mood bubble over its character (script_common.c: createMonochromonMoodBubble,
// renderMonochromonMoodBubble).
class StoryMoodBubble {
public:
  // The scene must outlive this object.
  explicit StoryMoodBubble(FieldFeature& scene) : scene_(&scene) {}

  void setSpecies(const assets::DigimonTable* species) { species_ = species; }
  void setEffectRules(const game::battle::EffectRules* effects) { effects_ = effects; }
  void take(const session::MoodBubbleShown& bubble);
  // The bubble's frames by the frame's time.
  void advance(double seconds);
  // Hands the story overlay the bubble's sprite, or none.
  void show();
  // The original's bubble object outlives the map, but every script takes it away before it ends
  // and the next map's VRAM holds other pictures: it goes with the map.
  void clear() { bubble_.clear(); }

private:
  FieldFeature* scene_;
  MoodBubble bubble_;
  double seconds_ = 0.0;
  const assets::DigimonTable* species_ = nullptr;
  const game::battle::EffectRules* effects_ = nullptr;
};

} // namespace dwe::app
