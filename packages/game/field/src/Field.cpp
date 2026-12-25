#include <Field.hpp>

#include <utility>

#include "tick/FieldTick.hpp"

namespace dwe::game::field {

Field::Field(scene::World& world, FieldRules rules, ScriptWarpSetup scriptWarps)
    : bodies_{.world = &world,
              .rules = std::move(rules),
              .player = world.create(),
              .partner = world.create()},
      terrain_(bodies_, [this] { triggers_.rememberCell(actors_.host().state().position); }),
      stage_(*this, bodies_), transition_(*this, bodies_), triggers_(*this, std::move(scriptWarps)),
      actors_(*this, bodies_),
      npcs_(world, bodies_.rules.npc, bodies_.rules.transition.frameSeconds) {}

void Field::reloadData(FieldRules rules, std::vector<ScriptWarp> scriptWarps) {
  bodies_.rules = std::move(rules);
  triggers_.warps().reload(std::move(scriptWarps));
  triggers_.exploration().forgetChoice();
  actors_.partner().follow().setGestureWait(bodies_.rules.partner.gestureIdlePlays);
  triggers_.warps().refresh();
}

void Field::tick(float seconds) {
  const bool held = startTick(*this, seconds);
  const bool wasFree = std::exchange(actors_.timing().playerFree(), false);
  const bool wasFollowing = std::exchange(actors_.partner().following(), false);
  bodies_.world->registry().get<scene::AnimationIntent>(bodies_.partner) = {};
  stage_.figures().tick(seconds);
  stage_.ride().carry();
  stage_.riders().carry();
  // The overlap watch looks at the ticks the player moves freely only; a hold starts it over.
  if (held) {
    actors_.spacing().watch().clear();
    // Held, the player has no click-to-move target to walk on to once let go.
    actors_.host().dropMoveTarget();
  }
  if (tickHeld(*this, seconds, wasFollowing)) {
    return;
  }
  // The release rule (releaseHandoff): after a script the partner first makes room on foot; right
  // after a load it runs at once, before the player can touch an enemy the map put on him.
  actors_.spacing().separateDue();
  if (fadeInHolds(*this, seconds)) {
    return;
  }
  tickFree(*this, seconds, wasFree, wasFollowing);
}

} // namespace dwe::game::field
