#pragma once

#include <BodyFace.hpp>
#include <LivesBox.hpp>

#include <vector>

#include "death/death/DeathCamera.hpp"
#include "death/death/DeathEffects.hpp"
#include "death/death/DeathSceneState.hpp"
#include "death/death/DeathStage.hpp"

namespace dwe::app {

// Everything a running death scene moves.
struct DeathParts {
  explicit DeathParts(const DeathSceneDesc& desc) : stage(desc) {}

  DeathRun run;
  DeathStage stage;
  DeathCamera camera;
  // The death's and the rebirth's effects, with their own rand() state for each scene.
  DeathEffects effects;
  screens::LivesBox livesBox;
  // The shared egg painted by the reborn egg's skin, made on the rebirth's first frame.
  std::vector<std::vector<BodyFace>> skinnedEgg;
};

// MURD_tickScene (murd.c:188), with MURD_renderIris drawn over the field until it is closed.
void stepLostLife(DeathParts& parts);
// DOOA_tick (dooa.c:1699): a partner with lives starts on frame 0 with its alive clip; one with
// none starts at the map frame, already gone.
void startDissolve(DeathParts& parts, bool livesLeft);
// DOOA_tickDissolve (dooa.c:303) with DOOA_renderDissolve's iris and the shard effect's objects.
void stepDissolve(DeathParts& parts);
// partner.c: partnerTickDying2: the rebirth, on black, once the story's death script is over.
void beginRebirth(DeathParts& parts);
// DOOA_tickRebirth (dooa.c:1020) with DOOA_renderRebirth.
void stepRebirth(DeathParts& parts);
// Plays the lives box's sound and shows it as it is this frame.
void showLivesBox(DeathParts& parts);
void finishDeath(DeathParts& parts);

} // namespace dwe::app
