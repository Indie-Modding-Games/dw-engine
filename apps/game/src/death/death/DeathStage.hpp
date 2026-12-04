#pragma once

#include <dwe/game/partner/life_rules.hpp>
#include <dwe/screens/field_hud_view.hpp>

#include <cstdint>
#include <optional>
#include <vector>

#include "death/death/DeathSceneState.hpp"
#include "field/FieldFeature.hpp"
#include "field/scene/FieldStage.hpp"
#include "scene_prims.hpp"
#include "scene_sounds.hpp"

namespace dwe::app {

class DeathEffects;

// What the death's scenes show on the field: the stage, the iris and the effects over it, the
// scene's sounds and the wake map.
class DeathStage {
public:
  explicit DeathStage(const DeathSceneDesc& desc) : desc_(desc) {}

  [[nodiscard]] const DeathSceneDesc& desc() const { return desc_; }
  [[nodiscard]] FieldStage& stage() { return stage_; }
  void show();

  // The scene's sounds of slot 8, kept until stopSounds (sound.c: stopSound stops them all).
  void playSound(std::int32_t sound);
  void stopSounds();

  [[nodiscard]] float partnerHeight() const;
  [[nodiscard]] float partnerRadius() const;
  // The partner's middle on the screen (murd.c: MURD_createLivesBox projects it), in percent of
  // the window; the window's middle when it is behind the camera.
  [[nodiscard]] screens::WindowFraction partnerPoint() const;

  // The iris on `frame` of its close to `end` (MURD_renderIris, DOOA_renderIrisWindow).
  void showIris(std::int32_t end, std::int32_t frame);
  void clearIris() { iris_.clear(); }
  [[nodiscard]] const std::vector<ScenePrim>& iris() const { return iris_; }
  // Draws the scene's primitives (the iris, the effects) into the stage and shows it, with the
  // stage's camera at the projection distance `focalLength`.
  void showEffects(DeathEffects& effects, float focalLength);

  // The wake map's first character (ENTITY_TABLE[2]), if it has one.
  [[nodiscard]] std::optional<scene::Entity> wakeHost() const;
  // The map the tamer wakes up on (map.c:5400 setDeathMap).
  [[nodiscard]] std::int32_t deathMap(const game::partner::WakeMap& wake) const;
  void enterWakeMap(std::int32_t map, std::int32_t exit);

private:
  DeathSceneDesc desc_;
  FieldStage stage_;
  HeldSceneSounds sounds_;
  // The iris's primitives this frame.
  std::vector<ScenePrim> iris_;
};

} // namespace dwe::app
