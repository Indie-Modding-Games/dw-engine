#include "boss_arrival_scene.hpp"

#include <AssetId.hpp>
#include <CoreLog.hpp>
#include <CoreMath.hpp>
#include <Field.hpp>
#include <MapDocument.hpp>
#include <SceneComponents.hpp>
#include <StoryPorts.hpp>

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "evolution/scene/EvolutionEffects.hpp"
#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"
#include "play/PlayEvents.hpp"
#include "scene_prims.hpp"

namespace dwe::app {

namespace {

// The original's field runs at 20 frames a second (main.c: gameLoop waits VSync(3)).
constexpr double OriginalFrameSeconds = 1.0 / 20.0;
// script_interp.c:1846: routine 51 reads ETCHI\BOSS_EFE.TMD for the rings.
constexpr std::string_view RingModel = "model/etchi/boss_efe";
// EAB_startBuildup: EAB_setModelColor(0x3c, 0x3c, 0x3c) on the rings' textured primitives, where
// 0x80 draws the texture as it is.
constexpr float RingShade = static_cast<float>(0x3c) / static_cast<float>(0x80);
// The sounds' slot: the boss bank routine 51 loaded.
constexpr std::int64_t SoundSlot = 8;
// 4096 for the model's own size.
constexpr float ScaleOne = 4096.0F;
// EAB_calculateCameraOrbit looks 100 over the boss's root bone.
constexpr float OrbitLookUp = 100.0F;
// EAB_renderParticle draws a side only when both ends are 0x20 to 0x1000 deep (the projected depth
// over 16).
constexpr float ParticleNearest = 0x20 * 16.0F;
constexpr float ParticleFarthest = 0x1000 * 16.0F;
constexpr float ChannelMax = 255.0F;
// ETCDAT/SPOT256.TIM: the glow the flashes draw.
constexpr std::string_view GlowImage = "texture/etcdat/spot256";
// The arrival's first NPC when no charge named the boss: ENTITY_TABLE[2].
constexpr std::size_t FirstNpc = 0;

// The boss's scripted animation when its clip played through (anim.c: animFrame == frameCount).
std::optional<std::int32_t> finishedAnimation(FieldFeature& scene,
                                              std::optional<scene::Entity> boss,
                                              std::optional<std::int64_t> character) {
  if (!boss || !character || !scene.parts().actors.actorAnimation.clipPlayedThrough(*boss)) {
    return std::nullopt;
  }
  return scene.field().npcs().scripts().scriptedAnimationOf(static_cast<std::int32_t>(*character));
}

// EAB_calculateCameraOrbit's camera round the boss, while the arrival has an orbit.
std::optional<render::Camera> orbitCamera(FieldFeature& scene, scene::Entity entity,
                                          const std::optional<game::field::BossOrbit>& orbit) {
  if (!orbit) {
    return std::nullopt;
  }
  // EAB_calculateCameraOrbit in the original's axes (y down), turned into world space: the boss's
  // root bone 100 up, the eye `distance` away at the angle plus the boss's facing, `height` up.
  const scene::Transform& transform =
      scene.queries().world().registry().get<scene::Transform>(entity);
  const glm::vec3 root =
      scene.parts().actors.actorPoses.entityNodePoint(entity, 0).value_or(transform.position);
  const glm::vec3 target = root + glm::vec3{0.0F, OrbitLookUp, 0.0F};
  const float angle = (static_cast<float>(orbit->angle) * 2.0F * std::numbers::pi_v<float> /
                       static_cast<float>(core::OriginalAnglePerTurn)) -
                      transform.yaw;
  const auto distance = static_cast<float>(orbit->distance);
  const glm::vec3 eye =
      target +
      core::fromOriginalAxes({distance * std::sin(angle), 0.0F, distance * std::cos(angle)}) +
      glm::vec3{0.0F, static_cast<float>(orbit->height), 0.0F};
  return render::Camera{.view = glm::lookAt(eye, target, glm::vec3{0.0F, 1.0F, 0.0F}),
                        .projection = scene.parts().view.camera.mapCamera().projection(),
                        .viewport = {}};
}

} // namespace

BossArrivalScene::BossArrivalScene(FieldFeature& scene, modules::EventBus* events)
    : scene_{&scene}, events_{events} {}

void BossArrivalScene::startBuildup(const session::BossBuildupStarted& request) {
  leaveMapIfChanged();
  character_ = request.character;
  seconds_ = 0.0;
  play(arrival_.startBuildup());
}

std::optional<scene::Entity> BossArrivalScene::boss() const {
  if (!character_ || !std::in_range<std::int32_t>(*character_)) {
    return std::nullopt;
  }
  return scene_->field().npcs().roster().entityOf(static_cast<std::int32_t>(*character_));
}

void BossArrivalScene::startArrival() {
  leaveMapIfChanged();
  if (!character_ && !scene_->queries().map().npcs.empty()) {
    character_ = scene_->queries().map().npcs.at(FirstNpc).scriptId;
  }
  waiting_ = true;
  play(arrival_.startArrival());
  settle();
}

void BossArrivalScene::settle() {
  if (!waiting_ || arrival_.arriving()) {
    return;
  }
  // tamerTickMachinedramonSpawn sets SOME_SCRIPT_SYNC_BIT once EAB_tick reads -1.
  waiting_ = false;
  publishOn(events_, PartnerSceneEnded{.scene = PartnerSceneKind::BossArrival});
}

void BossArrivalScene::leaveMapIfChanged() {
  const std::string& mapId = scene_->field().terrain().mapId();
  if (mapId == mapId_) {
    return;
  }
  mapId_ = mapId;
  if (arrival_.charging() || arrival_.arriving()) {
    core::logDebug("[port:story] the boss's charge goes with the map");
  }
  sounds_.stop();
  arrival_.clear();
  character_.reset();
  if (std::exchange(staged_, false)) {
    scene_->setStage({});
  }
}

void BossArrivalScene::advance(double seconds) {
  leaveMapIfChanged();
  if (!arrival_.charging() && !arrival_.arriving()) {
    seconds_ = 0.0;
    settle();
    return;
  }
  const std::optional<scene::Entity> entity = boss();
  const glm::vec3 point =
      entity ? scene_->queries().world().registry().get<scene::Transform>(*entity).position
             : glm::vec3{0.0F};
  seconds_ += seconds;
  while (seconds_ >= OriginalFrameSeconds) {
    seconds_ -= OriginalFrameSeconds;
    play(arrival_.frame(point, finishedAnimation(*scene_, entity, character_)));
  }
  settle();
}

void BossArrivalScene::play(const game::field::BossArrivalCues& cues) {
  if (cues.stopSounds) {
    sounds_.stop();
  }
  if (cues.animation && character_ && std::in_range<std::int32_t>(*character_)) {
    // startAnimation on the boss, as a script's play_animation (StoryStage::animate).
    game::field::Field& field = scene_->field();
    const auto scriptId = static_cast<std::int32_t>(*character_);
    if (field.npcs().scripts().setScriptedAnimation(scriptId, *cues.animation)) {
      if (const std::optional<scene::Entity> entity = boss()) {
        field.stage().script().animate(*entity, static_cast<std::uint32_t>(*cues.animation));
      }
    }
  }
  if (cues.bossSoundSlot) {
    if (const std::optional<scene::Entity> entity = boss()) {
      scene_->parts().actors.clipSounds.setNpcSoundSlot(*entity, *cues.bossSoundSlot);
    }
  }
  sounds_.play(cues);
}

void BossArrivalSounds::play(const game::field::BossArrivalCues& cues) {
  if (sound_ == nullptr) {
    return;
  }
  if (cues.heldSound) {
    held_ = sound_->playHeldSound(SoundSlot, *cues.heldSound);
  }
  if (cues.sound) {
    sound_->playSound(SoundSlot, *cues.sound);
  }
}

void BossArrivalSounds::stop() {
  if (const std::optional<std::int64_t> held = std::exchange(held_, std::nullopt);
      held && sound_ != nullptr) {
    sound_->stopHeldSound(*held);
  }
}

void BossArrivalScene::show() {
  const std::optional<scene::Entity> entity = boss();
  std::vector<scene::Entity> hidden;
  if (entity && arrival_.view().bossHidden) {
    hidden.push_back(*entity);
  }
  scene_->parts().actors.mapNpcActors.setHiddenNpcs(std::move(hidden));
  // EAB_renderBuildupRing and EAB_renderSpawnRing: turned half a turn, at the boss's place.
  std::vector<PropPlace> rings;
  if (entity) {
    const glm::vec3 place =
        scene_->queries().world().registry().get<scene::Transform>(*entity).position;
    const glm::mat4 turned = glm::rotate(glm::translate(glm::mat4{1.0F}, place),
                                         std::numbers::pi_v<float>, glm::vec3{0.0F, 1.0F, 0.0F});
    for (const auto& ring : arrival_.effects().rings()) {
      if (!ring) {
        continue;
      }
      const game::field::BossRingScale scale = game::field::bossRingScale(*ring);
      const float across = static_cast<float>(scale.across) / ScaleOne;
      rings.push_back(
          {.world = glm::scale(
               turned, glm::vec3{across, static_cast<float>(scale.high) / ScaleOne, across}),
           .joints = {},
           .tint = glm::vec4{glm::vec3{RingShade}, 1.0F}});
    }
  }
  if (auto id = assets::AssetId::parse(RingModel)) {
    scene_->parts().maps.props.setPosedProps(*id, std::move(rings));
  }
  showStage(entity);
}

namespace {

struct StagePaint {
  FieldFeature& scene;
  const ScenePrimFrame& frame;
};

void addWiredBoss(FieldStage& stage, const StagePaint& paint, scene::Entity entity,
                  std::int32_t solidShares, ruleset::Random& random) {
  const std::vector<BodyFace> faces = paint.scene.parts().overlays.sceneImages.npcFaces(entity);
  std::vector<SortedPrim> wired;
  for (auto first = faces.begin(); first != faces.end();) {
    const auto last = std::find_if(first, faces.end(),
                                   [&](const BodyFace& face) { return face.bone != first->bone; });
    const auto grey =
        WireGreyMin + static_cast<std::int32_t>(
                          random.next() % static_cast<std::uint32_t>(WireGreyMax - WireGreyMin));
    addWiredFaces(std::span{first, last},
                  {.share = solidShares,
                   .grey = grey,
                   .shade =
                       [&paint](const BodyFace& face) {
                         return glm::vec4{
                             paint.scene.parts().overlays.sceneImages.modelLight(face.normal),
                             1.0F};
                       }},
                  paint.frame, paint.scene.parts().overlays.sceneImages.whiteTexture(), wired);
    first = last;
  }
  std::vector<ScenePrim> sorted = sortedPrims(std::move(wired));
  stage.prims.insert(stage.prims.end(), sorted.begin(), sorted.end());
}

// EAB_renderParticle: four lines round the point, sorted far (0xf9f), opaque.
void addParticleLines(FieldStage& stage, const StagePaint& paint,
                      const game::field::BossParticle& particle) {
  const auto half = static_cast<float>(game::field::bossParticleHalfSide(particle));
  const std::array corners{particle.point + glm::vec3{half, 0.0F, half},
                           particle.point + glm::vec3{half, 0.0F, -half},
                           particle.point + glm::vec3{-half, 0.0F, -half},
                           particle.point + glm::vec3{-half, 0.0F, half}};
  const std::array<std::int32_t, 3> rgb = game::field::bossParticleColour(particle);
  const glm::vec4 colour{static_cast<float>(rgb[0]) / ChannelMax,
                         static_cast<float>(rgb[1]) / ChannelMax,
                         static_cast<float>(rgb[2]) / ChannelMax, 1.0F};
  const auto shown = [&paint](glm::vec3 point) {
    const float depth = paint.frame.depth(point);
    return depth > ParticleNearest && depth < ParticleFarthest;
  };
  for (std::size_t i = 0; i < corners.size(); ++i) {
    const glm::vec3 from = corners.at(i);
    const glm::vec3 to = corners.at((i + 1) % corners.size());
    if (!shown(from) || !shown(to)) {
      continue;
    }
    ScenePrim line{.shape = ScenePrim::Shape::Line,
                   .color = colour,
                   .texture = paint.scene.parts().overlays.sceneImages.whiteTexture()};
    line.corners[0].clip = clipBehind(paint.frame.clip(from));
    line.corners[1].clip = clipBehind(paint.frame.clip(to));
    stage.prims.push_back(line);
  }
}

void addParticles(FieldStage& stage, const StagePaint& paint,
                  const game::field::BossArrival& arrival) {
  for (const game::field::BossParticle& particle : arrival.effects().particles()) {
    addParticleLines(stage, paint, particle);
  }
}

// renderEFEFlash: EAB_tick's nine dark flashes, the glow's first half subtracted from the screen,
// in front of everything (ordering-table entry 0x22).
void addFlashes(FieldStage& stage, const StagePaint& paint,
                const game::field::BossArrival& arrival) {
  if (arrival.effects().flashes().empty()) {
    return;
  }
  const std::optional<rhi::TextureId> glow =
      paint.scene.parts().overlays.sceneImages.sceneImage(GlowImage);
  if (!glow) {
    return;
  }
  std::vector<SortedPrim> flashes;
  for (const game::field::BossFlash& flash : arrival.effects().flashes()) {
    addFlashPrims(EvolutionFlash{.position = core::fromOriginalAxes(glm::vec3{flash.point}),
                                 .mode = game::field::BossFlashMode,
                                 .fixedDepth = game::field::BossFlashOrder,
                                 .length = game::field::BossFlashFrames,
                                 .scaleFrom = 0,
                                 .scaleTo = flash.scaleTo,
                                 .colorFrom = glm::ivec3{game::field::BossFlashGreyFrom},
                                 .colorTo = glm::ivec3{game::field::BossFlashGreyTo},
                                 .progress = flash.progress},
                  paint.frame, paint.scene.parts().view.camera.mapCamera().desc().focalLength,
                  *glow, flashes);
  }
  std::vector<ScenePrim> sorted = sortedPrims(std::move(flashes));
  stage.prims.insert(stage.prims.end(), sorted.begin(), sorted.end());
}

// EAB_renderFlash: the whole screen less the level, in front of everything (subtractive).
void addBlackout(FieldStage& stage, rhi::TextureId white, const game::field::BossArrival& arrival) {
  const std::optional<std::int32_t> blackout = arrival.view().blackout;
  if (!blackout || *blackout <= 0) {
    return;
  }
  ScenePrim quad{.shape = ScenePrim::Shape::Quad,
                 .color = glm::vec4{glm::vec3{static_cast<float>(*blackout) / ChannelMax}, 1.0F},
                 .texture = white,
                 .blend = ScenePrimBlend::Subtractive};
  quad.corners[0].clip = {-1.0F, -1.0F, 0.0F, 1.0F};
  quad.corners[1].clip = {1.0F, -1.0F, 0.0F, 1.0F};
  quad.corners[2].clip = {-1.0F, 1.0F, 0.0F, 1.0F};
  quad.corners[3].clip = {1.0F, 1.0F, 0.0F, 1.0F};
  stage.prims.push_back(quad);
}

} // namespace

void BossArrivalScene::showStage(std::optional<scene::Entity> entity) {
  if (!arrival_.arriving()) {
    if (std::exchange(staged_, false)) {
      scene_->setStage({});
    }
    return;
  }
  FieldStage stage;
  if (arrival_.view().othersHidden) {
    stage.sceneryHidden = true;
    stage.partnerHidden = true;
    stage.shownNpc = entity;
    stage.shownProps = {std::string{RingModel}};
  }
  stage.camera = entity ? orbitCamera(*scene_, *entity, arrival_.view().orbit) : std::nullopt;
  const render::Camera seen = stage.camera.value_or(
      render::Camera{.view = scene_->parts().view.camera.mapCamera().view(),
                     .projection = scene_->parts().view.camera.mapCamera().projection(),
                     .viewport = {}});
  const ScenePrimFrame frame{.view = seen.view,
                             .projection = seen.projection,
                             .pixelScale = scene_->parts().view.camera.mapCamera().scale()};
  // model.c: renderDigimon draws the boss (entity 2) with renderWireframed while
  // ENTITY1_WIREFRAME_TOTAL is not 16: of its faces, those of the solid shares textured, the
  // others as lines of one grey an object.
  if (entity && arrival_.view().othersHidden &&
      arrival_.view().solidShares != game::field::BossSolidShares) {
    stage.shownNpcWired = true;
    addWiredBoss(stage, {.scene = *scene_, .frame = frame}, *entity, arrival_.view().solidShares,
                 wireRandom_);
  }
  addParticles(stage, {.scene = *scene_, .frame = frame}, arrival_);
  addFlashes(stage, {.scene = *scene_, .frame = frame}, arrival_);
  addBlackout(stage, scene_->parts().overlays.sceneImages.whiteTexture(), arrival_);
  scene_->setStage(stage);
  staged_ = true;
}

} // namespace dwe::app
