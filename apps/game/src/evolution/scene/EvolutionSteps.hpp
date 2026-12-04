#pragma once

#include <cstdint>
#include <optional>

#include "evolution/scene/EvolutionCamera.hpp"
#include "evolution/scene/EvolutionEffects.hpp"
#include "evolution/scene/EvolutionSceneState.hpp"
#include "field/FieldFeature.hpp"
#include "field/scene/FieldStage.hpp"
#include "scene_sounds.hpp"

namespace dwe::app {

// Everything a running evolution scene moves.
struct EvolutionParts {
  explicit EvolutionParts(const EvolutionSceneDesc& sceneDesc);

  EvolutionSceneDesc desc;
  EvolutionRun run;
  FieldStage stage;
  EvolutionCamera camera;
  // The breaking body, the rays, flashes and squares (evl.c's objects).
  EvolutionEffects effects;
  // The scene's sounds: the burst's two loop until the roar stops them (evl.c:504, stopSound).
  HeldSceneSounds sounds;
  EvolutionCancel cancel;
};

[[nodiscard]] const char* evolutionPhaseName(EvolutionPhase phase);

// A sound of the scene's bank, kept until stopEvolutionSounds (sound.c: playSound2).
void playEvolutionSound(EvolutionParts& parts, std::int32_t sound);
// sound.c: stopSound: every sound the scene still plays stops.
void stopEvolutionSounds(EvolutionParts& parts);

// State 0: the map's and the other characters' palettes fade to black, then the scenery goes.
void stepDimming(EvolutionParts& parts);
// State 1: the camera closes in on the partner and circles it until the burst.
void stepClosing(EvolutionParts& parts);
// State 2 (evl.c:410): the camera eases into its orbit, the partner grows and the new form shows.
void stepBursting(EvolutionParts& parts);
// State 3 to 4 (evl.c:569): the scenery comes back and the partner plays its last clip.
void restoreScenery(EvolutionParts& parts);
// EVL_applyEvolution (evl.c:1332): the new form, at its own size, idle.
void drawNewForm(EvolutionParts& parts);
// The effects' frame: their objects tick, then the stage takes their primitives, the bones they
// draw themselves and the palette's lift.
void showEvolutionEffects(EvolutionParts& parts);
void playEffectSounds(EvolutionParts& parts);

// The window in which the hold stops the scene.
[[nodiscard]] bool cancelWindow(const EvolutionParts& parts);
// One frame of the hold; whether it filled and the scene now stops.
bool stepCancelHold(EvolutionParts& parts);
// The held evolution goes on: the partner becomes the new form.
void commitHeld(EvolutionParts& parts);
void stepCancelling(EvolutionParts& parts);

// partnerTickEvolving (partner.c:774): the scene ends.
void finishEvolution(EvolutionParts& parts);

} // namespace dwe::app
