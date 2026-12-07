#pragma once

#include <EvolutionRules.hpp>

#include <glm/glm.hpp>

#include <cstdint>
#include <string>

#include "evolution_notice.hpp"

namespace dwe::assets {
struct DigimonTable;
}
namespace dwe::session {
class EvolutionAdapter;
class FishingAdapter;
class GameSession;
} // namespace dwe::session

namespace dwe::app {

class FieldFeature;

struct EvolutionSceneDesc {
  session::GameSession* session = nullptr;
  FieldFeature* scene = nullptr;
  // The sizes of the forms (DIGIMON_DATA radius and height); nullptr keeps the partner's size.
  const assets::DigimonTable* species = nullptr;
  // Whose ruleset has the scene (EvolutionAdapter::sceneRules); without one, or without a scene in
  // it, a new form is drawn at once. It also holds the evolutions a scene may stop.
  session::EvolutionAdapter* evolution = nullptr;
  // The length of one frame of the original (field rules, transition.frame_seconds).
  float frameSeconds = 0.0F;
  // The map's fishing, which stops while the scene runs (partnerTickEvolving); nullptr for none.
  session::FishingAdapter* fishing = nullptr;
};

// The original's states: the partner's walk up to the player (partnerTickEvolving sub state 1),
// the two waits of tickEvoSequenceLoading, then EVL_tickEvoSequence's 0 (dimming), 1 (camera),
// 2 (burst), 3 (camera back) and 4 (the last clip).
enum class EvolutionPhase : std::uint8_t {
  Idle,
  Approaching,
  Glowing,
  Gathering,
  Dimming,
  Closing,
  Bursting,
  Restoring,
  Finishing,
  Cancelling
};

// A form's sizes in the original's units.
struct EvolutionSize {
  float radius = 0.0F;
  float height = 0.0F;
};

// Where a running evolution scene is.
struct EvolutionRun {
  // The scene's rules as they were when it started: a tuned ruleset changes the next scene. Only
  // read while the scene is active, which starts after copying them.
  game::evolution::EvolutionSceneRules rules;
  EvolutionPhase phase = EvolutionPhase::Idle;
  std::int32_t frame = 0;
  double pendingSeconds = 0.0;
  // The form the field draws, and the one the scene ends on.
  std::string drawn;
  std::string target;
  // Whether the next approach tick holds the field and sends the partner to the player: on the
  // scene's first tick, once a care scene the evolution came from has let the field go.
  bool approachPending = false;
  // Whether the scene holds the field for care (the walk), to let it go at the end.
  bool heldField = false;
  // The burst clip ends in the ready one (EVL_tickEvoSequence's first check).
  bool burstClipPlaying = false;
  std::int32_t waitFrames = 0;
  // Each scene rolls its effects from its own seed.
  std::uint32_t effectSeed = 0;

  void setPhase(EvolutionPhase next);
};

// Hold to cancel: the scene shows an evolution the session holds, the control's state, the frames
// held and the frames of the fade out once full.
struct EvolutionCancel {
  bool heldScene = false;
  // The scene applied the held evolution: the Evolved event that follows is its own, not a new
  // evolution to show.
  bool committed = false;
  bool down = false;
  CancelHold hold;
  std::int32_t fade = 0;
};

} // namespace dwe::app
