#pragma once

#include <dwe/game/field/rules.hpp>
#include <dwe/game/partner/life_rules.hpp>

#include <glm/glm.hpp>

#include <algorithm>
#include <cstdint>
#include <string>

namespace dwe::assets {
struct DigimonTable;
}
namespace dwe::modules {
class EventBus;
}
namespace dwe::session {
class FishingAdapter;
class GameSession;
class StoryAdapter;
class StoryScenes;
} // namespace dwe::session
namespace dwe::ui {
class Ui;
}

namespace dwe::app {

class FieldFeature;

struct DeathSceneDesc {
  session::GameSession* session = nullptr;
  FieldFeature* scene = nullptr;
  // The story's triggers and variables pick the wake map; nullptr wakes on the early one.
  const session::StoryAdapter* story = nullptr;
  // When the story plays the deaths (StoryScenes::playsDeath), the scenes start when it asks;
  // nullptr, or a story that does not, starts them from the partner's events.
  const session::StoryScenes* scenes = nullptr;
  // The field's fades: the length of a frame and the shades of fade.c.
  game::field::TransitionRules transition;
  // Where the lost life's lives box shows; nullptr shows none.
  ui::Ui* ui = nullptr;
  // The species' heights, for the partner's middle the lives box grows from; nullptr grows it from
  // the partner's feet.
  const assets::DigimonTable* species = nullptr;
  // The map's fishing, which stops while a death's scene runs and comes back once it, and the
  // rebirth, end (partnerTickDying, partnerTickDying2); nullptr for none.
  session::FishingAdapter* fishing = nullptr;
  // Where a story's death scene's end is published (PartnerSceneEnded); nullptr publishes nothing.
  modules::EventBus* events = nullptr;
};

enum class DeathPhase : std::uint8_t {
  Idle,
  // MURD_tickScene.
  LostLifeAlone,
  LostLifeFadeOut,
  LostLifeFadeIn,
  // DOOA_tickDissolve.
  Dissolve,
  // The story's death script runs between the death and the rebirth (the egg box).
  AwaitRebirth,
  // DOOA_tickRebirth, and the wait for its last clip.
  Rebirth,
  RebirthFinish
};

enum class DeathSceneKind : std::uint8_t { LostLife, Death, Rebirth };

struct DeathPending {
  DeathSceneKind kind = DeathSceneKind::LostLife;
  std::int32_t lives = 0;
};

// The first scene's effects roll from the original's first rand() state.
inline constexpr std::uint32_t DeathFirstEffectSeed = 0x3039;

// Where a running scene is.
struct DeathRun {
  // The scenes' rules as they were when the scene started: a tuned ruleset changes the next one.
  // Only read while a scene runs, which begins after copying them.
  game::partner::LifeScenes rules;
  // The form the scene ends on (the reborn baby).
  std::string baby;
  DeathPhase phase = DeathPhase::Idle;
  std::int32_t frame = 0;
  std::int32_t lives = 0;
  // The map the tamer wakes up on, picked when the scene starts.
  std::int32_t deathMap = 0;
  double pendingSeconds = 0.0;
  float fade = 0.0F;
  std::int32_t waitFrames = 0;
  // Whether the scene is one the story asked for.
  bool storyScene = false;
  // The effects' rand() state for the next scene.
  std::uint32_t effectSeed = 0;
  // The egg of TAMA.TMD the rebirth shows (the baby's place among the rebirth's babies).
  std::int32_t eggSlot = 0;
  // Where the partner stood when the death started (DOOA_SAVED_LOCATION and its rotation).
  glm::vec3 savedFeet{0.0F};
  float savedYaw = 0.0F;
  // Where it stands from frame 0x56 on, facing the player.
  float sceneYaw = 0.0F;

  void setPhase(DeathPhase next);
  // Whether a moment that runs once has come: the frame reached it and it has not run yet.
  [[nodiscard]] bool reached(std::int32_t at) const { return frame == at; }
};

// A linear step from `start` at t0 to `end` at t1 (effect_common.c: lerp, inside its range).
[[nodiscard]] inline std::int32_t deathLerpFrames(std::int32_t start, std::int32_t end,
                                                  std::int32_t t0, std::int32_t t1,
                                                  std::int32_t t) {
  if (t1 == t0) {
    return end;
  }
  const std::int32_t clamped = std::clamp(t, std::min(t0, t1), std::max(t0, t1));
  return start + ((end - start) * (clamped - t0) / (t1 - t0));
}

} // namespace dwe::app
