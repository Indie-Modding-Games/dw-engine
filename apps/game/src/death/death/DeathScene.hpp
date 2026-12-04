#pragma once

#include <dwe/assets/digimon_table.hpp>
#include <dwe/game/partner/events.hpp>
#include <dwe/game/story/partner_routines.hpp>
#include <dwe/session/fishing_adapter.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/story_adapter.hpp>
#include <dwe/session/story_scenes.hpp>
#include <dwe/ui/ui.hpp>

#include <deque>
#include <span>
#include <string_view>
#include <vector>

#include "death/death/DeathSteps.hpp"
#include "play/PlayEvents.hpp"

namespace dwe::app {

// Whether the player stays on the wake map this tick: from a lost life's or a death's scene until
// the story's script after it ends (the elder's words, the egg box and the rebirth), with `held`
// what the last tick gave.
[[nodiscard]] constexpr bool deathHoldsWakeMap(bool held, bool sceneActive, bool scriptRunning) {
  return sceneActive || (held && scriptRunning);
}

// The lost life's lives box on its document (ui/lives_box/document).
inline constexpr std::string_view LivesBoxDocument = "lives_box";

// The scenes of a lost life (murd.c: MURD_tickScene), a death (dooa.c: DOOA_tickDissolve) and the
// rebirth that follows it (DOOA_tickRebirth): an iris closes on the partner, which stands alone on
// black; at a death the camera comes round to it, its body breaks into wireframe and shards, a
// light comes down and the shards flicker; the player wakes up on the wake map; at the rebirth the
// shards close into an egg, which flashes and breaks around the new baby while the scenery comes
// back. The session already took the life, or killed the partner and gave it its new form; the
// scenes only show it.
class DeathScene {
public:
  // The desc's pointees must outlive the scene. The scenes are the session's life rules'
  // (life.scenes); without them the partner changes at once.
  explicit DeathScene(const DeathSceneDesc& desc) : parts_(desc) {}

  // Whether a scene runs or waits to.
  [[nodiscard]] bool active() const {
    return parts_.run.phase != DeathPhase::Idle || !pending_.empty();
  }
  // Whether the field and the game time wait for the scene: a scene the story asked for leaves
  // them to the story's script, which holds the player itself.
  [[nodiscard]] bool holdsField() const { return active() && !parts_.run.storyScene; }

  // How much the scene's fade takes away from the screen, from 0 (nothing) to 1 (black).
  [[nodiscard]] float fadeLevel() const { return parts_.run.fade; }

  // Takes the partner's lost lives, deaths and rebirths for the scenes and returns the events left
  // for showPartnerEvents.
  [[nodiscard]] std::vector<game::partner::PartnerEvent>
  take(std::span<const game::partner::PartnerEvent> events);

  // Runs the scene; a scene taken during a battle starts once the field is back.
  void tick(double seconds);

  // Plays a scene of call_partner_routine the story asked for: 9 and 7, a lost life (murd.c), 3, a
  // death (dooa.c: DOOA_tick), and 4, the rebirth (partnerTickDying2). False for another scene, or
  // with no scenes in the rules.
  bool play(game::story::PartnerScene scene);

private:
  [[nodiscard]] bool scenesOff() const;
  void begin(const DeathPending& pending);
  void step();

  DeathParts parts_;
  std::deque<DeathPending> pending_;
  // A LostLife with no lives left: the death that follows starts from the lost life's scene.
  bool lastLifeLost_ = false;
};

} // namespace dwe::app
