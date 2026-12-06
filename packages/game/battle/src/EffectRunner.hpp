#pragma once

#include <BattleState.hpp>
#include <EffectBodies.hpp>
#include <EffectScript.hpp>
#include <EffectShapes.hpp>
#include <EffectSounds.hpp>
#include <EffectView.hpp>
#include <HitParticles.hpp>
#include <RulesetRandom.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "mechanics/effects/EffectEngine.hpp"

namespace dwe::game::battle {

// The battle's effect scripts, run as the original runs them once per battle frame
// (battle_effect.c: BTL_startEFE, BTL_tickEFEEngine, BTL_renderEFEEngine, BTL_runEFEScript) over
// each slot's own copy of its data. The sub-ops do the original's maths and read the fighters
// through EffectBodies; their sounds go to EffectSounds and what the render scripts draw to
// draws(). The hit checks answer from the battle's own hits (noteHit) instead of the original's
// collision boxes. Frames, spawns, branches and calls follow the original, so each sound plays and
// each sprite moves on the frame the original's does.
class EffectRunner {
public:
  explicit EffectRunner(EffectSounds& sounds, std::uint32_t seed = 0);

  // The fighters the effects read; without them the effects start at the world's origin.
  void setBodies(const EffectBodies& bodies) { engine_.fighters.set(bodies); }
  // The scripts' rand() draws (load_random, get_scattered_spawn_position, select_random_target)
  // come from `rolls` from now on, which must outlive this, instead of the runner's own sequence:
  // with the battle's rolls from the original's generator (Battle::originalRolls) they take the
  // original's numbers in the original's order (the effects run after the fighters each frame,
  // BTL_battleTickFrame: tickObjects). Nothing goes back to the runner's own sequence. The
  // particles the scripts put on the attacker (add_source_particles) take the battle's fighter
  // particles from `particles` (Battle::hitParticles), which must outlive this, and their draws
  // from `rolls`, else from the particles' own; without `particles` they are skipped.
  void useRolls(ruleset::Random* rolls, HitParticles* particles = nullptr) {
    engine_.rolls.use(rolls);
    engine_.particles = particles;
  }
  // What the battle's camera shows this frame (by default the original's screen and a camera
  // that looks along z).
  void setView(const EffectView& view) { engine_.camera.setView(view); }

  // Loads a technique's effect for the battle and runs its init script (battle_effect.c:
  // BTL_loadMoveEFE, BTL_loadNextEFEFile), returning its slot.
  std::size_t load(assets::EffectScript script);

  // Runs a slot's start script for an attack of `source` at `target` (BTL_startEFE; the first
  // spawn takes the battle's attacker and its target). Returns the first instance
  // it spawned, which stop() takes, or nothing.
  std::optional<std::size_t> start(std::size_t slot, std::optional<FighterId> source = std::nullopt,
                                   std::optional<FighterId> target = std::nullopt);
  // Ends a running effect early (battle_main.c: BTL_removeMoveEffect, BTL_stopEFESubEffect).
  void stop(std::size_t slot, std::size_t section);
  // One battle frame: every running sub-effect's tick script, then the held sounds of the
  // sub-effects that ended (BTL_tickEFEEngine).
  void tick();
  // The battle hit with the attack the slot plays: the slot's next hit check reports it.
  void noteHit(std::size_t slot);
  // Stops every held sound (battle_effect.c: BTL_removeEFEEngine, BTL_stopEFESounds).
  void stopAll();
  // Runs every running sub-effect's render script (BTL_renderEFEEngine) and keeps what they drew
  // for draws(), until the next render.
  void render();
  [[nodiscard]] const std::vector<EffectDraw>& draws() const { return engine_.draws; }
  // Whether a script hid the map's layer this frame (battle_effect.c: BTL_disableMapLayer).
  [[nodiscard]] bool mapHidden() const { return engine_.mapHidden; }

  // The palette rows the slot's scripts rewrote so far.
  [[nodiscard]] const EffectPalettes& palettes(std::size_t slot) const;

  // Whether a sub-effect of the slot still runs.
  [[nodiscard]] bool running(std::size_t slot) const;

  // The hit checks test the effects' instances against the fighters' bodies, as the original's do
  // (aabb.c: findAABBHitEntity; battle_effect.c: BTL_applyRadiusAttackHit, BTL_applyLineAttackHit,
  // BTL_checkTargetCollision), instead of answering from the battle's hits; every fighter they or
  // hit_target hit is kept in touched(), in order. For the battle's flight probe (flights.hpp).
  void touchBodies(bool on) { engine_.probe.on = on; }
  [[nodiscard]] const std::vector<EffectTouch>& touched() const { return engine_.probe.touched; }
  // The fighter's touch came back as a block (battle_main.c: BTL_tickAttackHits clears its isHit):
  // the checks of every slot may touch it again.
  void releaseTouch(FighterId fighter);
  // How many times the scripts turned their source to its target (battle_effect.c:
  // BTL_faceTargetEntity); the battle turns the fighter itself, on the frames the probe saw it.
  [[nodiscard]] std::size_t targetFacings() const { return engine_.probe.facings; }

private:
  EffectEngine engine_;
};

} // namespace dwe::game::battle
