#include "field/effects/FieldFx.hpp"

#include <dwe/assets/map_table.hpp>
#include <dwe/game/battle/hit_particles.hpp>
#include <dwe/render/map_camera.hpp>
#include <dwe/render/map_layers.hpp>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "evolution/scene/EvolutionEffects.hpp"
#include "field/actors/ActorPoses.hpp"
#include "field/actors/FieldActor.hpp"
#include "field/actors/FieldCast.hpp"
#include "field/battle/BattleVisuals.hpp"
#include "field/camera/FieldCamera.hpp"
#include "field/effects/FieldEffects.hpp"
#include "field/effects/SceneImages.hpp"
#include "field/map/MapEntry.hpp"
#include "field/scene/FieldCore.hpp"
#include "scene_prims.hpp"

namespace dwe::app {

namespace {

// ETCDAT/ETCTIM.BIN entries 2 and 3 and ETCDAT/SPOT256.TIM (field_effects.hpp).
constexpr std::string_view EffectSheet = "texture/etcdat/etctim/002";
constexpr std::string_view ButterflySheet = "texture/etcdat/etctim/003";
constexpr std::size_t CloudPalette = 0;
constexpr std::size_t ParticlePalette = 1;
constexpr std::size_t ButterflyPalette = 2;
constexpr std::size_t FighterParticlePalette = 2;
constexpr std::string_view GlowImage = "texture/etcdat/spot256";
// overworld.c: renderNinjamonEffect puts the smoke's objects in ordering-table entry 10.
constexpr std::int32_t SmokeOrderValue = 10;

} // namespace

std::optional<std::int32_t> FieldFx::screenNumber() const {
  const assets::MapEntry* entry =
      core_.mapTable ? core_.mapTable->find(core_.map.document.id) : nullptr;
  if (entry == nullptr || !entry->originalIndex) {
    return std::nullopt;
  }
  return entry->index;
}

void FieldFx::startObjectSmoke() {
  const render::MapDepthLayers& layers = fieldCamera_.mapLayers();
  std::vector<glm::ivec2> places;
  for (std::size_t i = 0; i < std::min(ObjectSmoke::Objects, layers.instanceCount()); ++i) {
    places.emplace_back(*layers.position(i));
  }
  state_.objectSmoke.start(places);
  state_.objectSmokeSeconds = 0.0;
}

std::optional<glm::vec3> FieldFx::partnerConditionPoint() const {
  if (!state_.partnerConditionPoint || !cast_.partnerActor) {
    return std::nullopt;
  }
  return actorPoses_.nodePoint(*cast_.partnerActor, state_.partnerConditionPoint->first,
                               state_.partnerConditionPoint->second);
}

std::vector<ScenePrim> FieldFx::drawEffects() {
  const render::MapCamera& camera = core_.mapRenderer->camera();
  FieldEffectView view{
      .frame = {.view = camera.view(),
                .projection = camera.projection(),
                .pixelScale = camera.scale()},
      .focalLength = camera.desc().focalLength,
      .images = {.clouds = sceneImages_.stpSceneImage(EffectSheet, CloudPalette),
                 .particles = sceneImages_.stpSceneImage(EffectSheet, ParticlePalette),
                 .butterfly = sceneImages_.stpSceneImage(ButterflySheet, ButterflyPalette),
                 .glow = sceneImages_.sceneImage(GlowImage),
                 .fighterParticles =
                     sceneImages_.stpSceneImage(EffectSheet, FighterParticlePalette)},
      .butterflyCentre = std::nullopt,
      .battle = nullptr,
      .progress = 1.0F};
  const bool smooth = core_.field->smoothMotion() && core_.frame.drawAhead.has_value();
  if (smooth) {
    view.progress = state_.fieldEffects.progress(*core_.frame.drawAhead,
                                                 core_.field->rules().transition.frameSeconds);
  }
  if (state_.fieldEffects.shown().butterfly.has_value() && state_.partnerConditionPoint &&
      !core_.stage.partnerHidden) {
    view.butterflyCentre =
        actorPoses_.nodePoint(*cast_.partnerActor, state_.partnerConditionPoint->first,
                              state_.partnerConditionPoint->second);
    // The partner as it is drawn gliding, not where its tick left it.
    if (smooth && view.butterflyCentre) {
      *view.butterflyCentre +=
          actorPoses_.drawnPose(cast_.partnerActor->entity, core_.frame.drawAlpha).position -
          actorPoses_.heldPlace(*cast_.partnerActor).position;
    }
  }
  const FieldBattleParticles battle = battleParticles();
  if (battleVisualsState_.hitParticles) {
    view.battle = &battle;
  }
  return state_.fieldEffects.draw(view);
}

void FieldFx::advanceObjectSmoke(double seconds) {
  if (!state_.objectSmoke.active()) {
    return;
  }
  render::MapDepthLayers& layers = fieldCamera_.mapLayers();
  const std::size_t count = std::min(ObjectSmoke::Objects, layers.instanceCount());
  const double frameSeconds = core_.field->rules().transition.frameSeconds;
  state_.objectSmokeSeconds += seconds;
  while (state_.objectSmoke.active() && state_.objectSmokeSeconds >= frameSeconds) {
    state_.objectSmokeSeconds -= frameSeconds;
    std::vector<glm::ivec2> places;
    for (std::size_t i = 0; i < count; ++i) {
      places.emplace_back(*layers.position(i));
    }
    const bool done = state_.objectSmoke.frame(places);
    for (std::size_t i = 0; i < count; ++i) {
      layers.setPosition(i, glm::vec2{places[i]});
      layers.setOrderValue(i, SmokeOrderValue);
      if (done) {
        layers.setHidden(i, true);
      }
    }
  }
}

// efe.c: the battle's sparks and clouds as the field's, and each fighter particle on its node of
// the fighter's model as it is posed now (bone->posMatrix.workm.t).
FieldBattleParticles FieldFx::battleParticles() const {
  FieldBattleParticles out;
  if (!battleVisualsState_.hitParticles) {
    return out;
  }
  using game::battle::HitParticles;
  // Smooth motion draws them between the last frame's and this one's (battle_glide.hpp).
  const HitParticles* last =
      battleVisualsState_.hitParticlesFrom ? &*battleVisualsState_.hitParticlesFrom : nullptr;
  const auto sparks = battleVisualsState_.hitParticles->sparkSlots();
  for (std::size_t slot = 0; slot < sparks.size(); ++slot) {
    const std::optional<HitParticles::SparkFx>& spark = sparks[slot];
    const std::optional<glm::ivec3> color = spark ? fieldSparkColor(spark->kind) : std::nullopt;
    if (!color) {
      continue;
    }
    out.sparks.push_back(
        {.position = {spark->position[0], spark->position[1], spark->position[2]},
         .mode = static_cast<std::int32_t>(spark->spark),
         .color = *color,
         .state = spark->state,
         .timer = spark->timer,
         .endFrame = spark->endFrame,
         .spread = spark->spread,
         .behind = sparkBehind(last, slot, *spark, battleVisualsState_.visualsProgress)});
  }
  for (const HitParticles::Cloud& cloud : battleVisualsState_.hitParticles->clouds()) {
    out.clouds.push_back({.x = cloud.x,
                          .z = cloud.z,
                          .state = cloud.state,
                          .behind = cloudBehind(last, cloud, battleVisualsState_.visualsProgress)});
  }
  for (const std::optional<HitParticles::FighterParticle>& particle :
       battleVisualsState_.hitParticles->fighterParticleSlots()) {
    if (!particle || particle->fighter >= battleVisualsState_.statusBodies.size()) {
      continue;
    }
    const FieldActor* actor =
        cast_.fighterActor(battleVisualsState_.statusBodies[particle->fighter].npc);
    const std::optional<glm::vec3> node =
        actor != nullptr ? actorPoses_.nodePoint(*actor, static_cast<std::uint32_t>(particle->node),
                                                 glm::vec3{0.0F})
                         : std::nullopt;
    if (node) {
      out.motes.push_back({.position = *node, .look = particle->look, .timer = particle->timer});
    }
  }
  return out;
}

} // namespace dwe::app
