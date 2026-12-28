#pragma once

#include <BattleRules.hpp>
#include <FieldClock.hpp>
#include <SessionStoryProps.hpp>
#include <WhiteFade.hpp>

#include <string>

#include "screen_shake.hpp"
#include "story/props/StoryLedgeFall.hpp"
#include "story/props/StoryMapProps.hpp"
#include "story/props/StoryMoodBubble.hpp"

namespace dwe::assets {
struct DigimonTable;
} // namespace dwe::assets

namespace dwe::session {
class StoryScenes;
} // namespace dwe::session

namespace dwe::app {

class FieldFeature;
class BossArrivalScene;

// The app's side of the story's props (session/story_props.hpp): it draws the Drill Tunnel's dirt
// cart in front of the partner (map_object.c: renderDirtCartModel), the dirt pile, the boulder and
// Trash Mountain's giant poop (renderDirtPile, renderBoulder, renderTrainingPoop) as models of the
// packs, shakes and reddens the screen for routine 34 (map.c: tickMeramonShake), fades the screen
// to white and back for routines 45 and 46 (fade.c: fadeToWhite, fadeFromWhite), hangs the shop
// rival's mood bubble over its character (script_common.c: renderMonochromonMoodBubble), moves a
// map sprite to a character's node (overworld.c: spawnSpriteAtEntity) and draws the Angemon
// shrine's pedestal (renderAngemonPedestal) and Toy Town's gearbox and boxes, opening the selected
// box's lid a step an original frame (renderGearbox, renderToyTownBoxes), and the ice sanctuary's
// teleport crystals (renderWarpCrystals), and lets the Great Canyon's ledge fall. Entering a map
// takes the cart, the pile, the boulder, the pedestal, the gearbox and the boxes away
// (map_object.c: unloadMapParts).
class FieldStoryProps {
public:
  // The scene must outlive this object.
  explicit FieldStoryProps(FieldFeature& scene);

  // The species table, for where a character's mood bubble hangs (its condition point); without it
  // no bubble shows.
  void setSpecies(const assets::DigimonTable* species) { bubble_.setSpecies(species); }
  // The species each variant borrows its condition point from (condition_point.hpp); without them
  // each species uses its own row.
  void setEffectRules(const game::battle::EffectRules* effects) { bubble_.setEffectRules(effects); }
  // Where the final boss's charge goes (routine 40); without it the charge is not shown.
  void setBossArrival(BossArrivalScene* boss) { boss_ = boss; }

  // Takes the story's requests, once a frame, after a map change is seen.
  void update(session::StoryScenes& scenes);
  // Advances the shake, the boxes' lids and the fade to white by the frame's time; they go on in a
  // battle, as the original's objects do.
  void advance(double seconds, features::field::FieldClock clock);
  // Hands the scene this frame's models and shake.
  void show();
  // How much white the story's fade adds to the screen, from 0 to 1 (render::ScreenFade).
  [[nodiscard]] float whiteness() const { return whiteFade_.whiteness(); }

private:
  void take(const session::StoryPropRequest& request);
  void startWhiteFade(const session::WhiteFadeStarted& fade);

  FieldFeature* scene_;
  std::string mapId_;
  StoryMapProps mapProps_;
  StoryMoodBubble bubble_;
  ScreenShake shake_;
  StoryLedgeFall ledge_;
  // The fade to white and the time toward its next frame.
  game::field::WhiteFade whiteFade_;
  double whiteSeconds_ = 0.0;
  BossArrivalScene* boss_ = nullptr;
};

} // namespace dwe::app
