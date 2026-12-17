#include "death/death/DeathStage.hpp"

#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <DigimonTable.hpp>
#include <FieldParts.hpp>
#include <GameSession.hpp>
#include <MapCamera.hpp>
#include <MapDocument.hpp>
#include <StoryAdapter.hpp>

#include <cmath>
#include <string_view>
#include <utility>

#include "core/ui/Messages.hpp"
#include "death/death/DeathEffects.hpp"
#include "death/death/DeathGeometry.hpp"

namespace dwe::app {
namespace {

// MURD_createLivesBox grows the box from the partner's middle: half its height over its feet.
constexpr float PartnerMiddle = 0.5F;
constexpr double DeathPercent = 100.0;
constexpr screens::WindowFraction WindowMiddle{.x = 50.0, .y = 50.0};
// The evolution's images: the iris and the flashes are SPOT256, the sparks DEFEFF's palette 1.
constexpr std::string_view GlowImageSource = "texture/etcdat/spot256";
constexpr std::string_view SparkImageSource = "texture/etcdat/defeff?palette=1";
// MURD_renderScene and DOOA_renderDissolve draw the iris while the frame is below 0x24.
constexpr std::int32_t IrisUntil = 0x24;
// The partner's bones a mask can hide.
constexpr std::uint32_t DeathBitsPerMask = 64;

const assets::DigimonRow* partnerRow(const DeathSceneDesc& desc) {
  return desc.species != nullptr ? desc.species->find(desc.session->care().partnerView().species)
                                 : nullptr;
}

} // namespace

void DeathStage::show() {
  desc_.scene->setStage(stage_);
}

void DeathStage::playSound(std::int32_t sound) {
  sounds_.play(desc_.session->audio().sound(), sound);
}

void DeathStage::stopSounds() {
  sounds_.stopAll(desc_.session->audio().sound());
}

float DeathStage::partnerHeight() const {
  const assets::DigimonRow* row = partnerRow(desc_);
  return row != nullptr ? static_cast<float>(row->height) : 0.0F;
}

float DeathStage::partnerRadius() const {
  const assets::DigimonRow* row = partnerRow(desc_);
  return row != nullptr ? static_cast<float>(row->radius) : 0.0F;
}

screens::WindowFraction DeathStage::partnerPoint() const {
  const assets::DigimonRow* row = partnerRow(desc_);
  glm::vec3 middle = desc_.scene->field().actors().partner().state().position;
  if (row != nullptr) {
    middle.y += static_cast<float>(row->height) * PartnerMiddle;
  }
  const std::optional<glm::vec2> fraction =
      desc_.scene->parts().view.camera.worldToWindowFraction(middle);
  if (!fraction) {
    return WindowMiddle;
  }
  return {.x = fraction->x * DeathPercent, .y = fraction->y * DeathPercent};
}

void DeathStage::showIris(std::int32_t end, std::int32_t frame) {
  // MURD_renderIris and DOOA_renderIrisWindow: around the partner's middle; once it is no larger
  // than the partner (MURD_isDigimonLargerThanIris, DOOA_hasIrisClosed), the partner is drawn over
  // it (MURD_renderDigimon at entry 0x21).
  iris_.clear();
  FieldFeature& scene = *desc_.scene;
  const std::optional<rhi::TextureId> spot =
      scene.parts().overlays.sceneImages.sceneImage(GlowImageSource);
  if (frame >= IrisUntil || !spot) {
    return;
  }
  const render::MapCamera& map = scene.parts().view.camera.mapCamera();
  const ScenePrimFrame prims{
      .view = map.view(), .projection = map.projection(), .pixelScale = map.scale()};
  const float height = partnerHeight();
  const glm::vec3 middle = scene.field().actors().partner().state().position +
                           glm::vec3{0.0F, height * PartnerMiddle, 0.0F};
  const float depth = prims.depth(middle);
  if (depth <= 0.0F) {
    return;
  }
  const std::int32_t radius = irisRadius(0, end, frame);
  // getDistance(radius * 2, height, radius * 2), seen at the projection distance.
  const float across = 2.0F * partnerRadius();
  const float size = std::sqrt((across * across * 2.0F) + (height * height));
  const float pixels = size * map.desc().focalLength / depth;
  glm::vec4 centre = prims.clip(middle);
  if (irisWithinPartner(radius, pixels)) {
    // Behind the partner, which MURD_renderDigimon draws again over it, and over the rest: the
    // scenery is no longer drawn, so that nothing nearer than the partner's back shows through.
    stage_.sceneryHidden = true;
    const glm::vec3 eye{glm::inverse(prims.view)[3]};
    const glm::vec4 back = prims.clip(middle + (glm::normalize(middle - eye) * size));
    centre.z = back.z / back.w * centre.w;
  } else {
    centre = clipInFront(centre);
  }
  iris_ = irisPrims(centre, radius, *spot);
}

void DeathStage::showEffects(DeathEffects& effects, float focalLength) {
  // The body's bones the effects draw as wireframe are not drawn by the field.
  FieldFeature& scene = *desc_.scene;
  stage_.partnerHiddenBones = 0;
  const EvolutionBody& body = scene.parts().overlays.sceneImages.partnerBody();
  if (effects.bodyShare() != DeathFullShare) {
    for (std::uint32_t bone = 0; bone < body.boneCount() && bone < DeathBitsPerMask; ++bone) {
      stage_.partnerHiddenBones |= std::uint64_t{1} << bone;
    }
  }
  stage_.prims.clear();
  show();
  const render::MapCamera& map = scene.parts().view.camera.mapCamera();
  DeathView view{
      .frame = {.view = map.view(), .projection = map.projection(), .pixelScale = map.scale()},
      .focalLength = map.desc().focalLength,
      .white = scene.parts().overlays.sceneImages.whiteTexture(),
      .glow = scene.parts().overlays.sceneImages.sceneImage(GlowImageSource),
      .spark = scene.parts().overlays.sceneImages.sceneImage(SparkImageSource)};
  if (stage_.camera) {
    view.frame.view = stage_.camera->view;
    view.frame.projection = stage_.camera->projection;
    view.focalLength = focalLength;
  }
  std::vector<ScenePrim> prims = effects.draw(body, view);
  prims.insert(prims.end(), iris_.begin(), iris_.end());
  stage_.prims = std::move(prims);
  show();
}

std::optional<scene::Entity> DeathStage::wakeHost() const {
  // ENTITY_TABLE[2]: the map's first character.
  const auto& npcs = desc_.scene->queries().map().npcs;
  if (npcs.empty()) {
    return std::nullopt;
  }
  return desc_.scene->field().npcs().roster().entityOf(npcs.front().scriptId);
}

std::int32_t DeathStage::deathMap(const game::partner::WakeMap& wake) const {
  // MURD_tick (murd.c:780, with lives left) and DOOA_tick (dooa.c:1734) pick the map when their
  // scene starts (map.c:5400 setDeathMap).
  bool storyMap = false;
  if (desc_.story != nullptr) {
    const game::story::StoryState& state = desc_.story->state();
    for (const std::int32_t trigger : wake.storyTriggers) {
      storyMap = storyMap || state.trigger(trigger).value_or(false);
    }
    storyMap = storyMap || std::cmp_greater_equal(state.variable(wake.storyVariable).value_or(0),
                                                  wake.storyVariableAtLeast);
  }
  const std::int32_t map = storyMap ? wake.storyMap : wake.earlyMap;
  core::logDebug("[port:death] setDeathMap (map.c:5400): map={} exit={}", map, wake.exit);
  return map;
}

void DeathStage::enterWakeMap(std::int32_t map, std::int32_t exit) {
  // map.c:5420 changeToDeathMap: the map the scene picked when it started. The map's load in the
  // background (waitForDeathMapLoading) has no counterpart: the field loads it when it enters it.
  // dooa.c:357 then calls setSomeDyingState (tamer state 6, partner state 8 sub state 2, the
  // camera put): the scene or the story's script already holds the player and the camera.
  core::logDebug("[port:death] changeToDeathMap (map.c:5420): map={} exit={}", map, exit);
  if (auto entered = desc_.scene->parts().maps.mapEntry.enterOriginalMap(map, exit); !entered) {
    core::logWarning(
        "{}", core::formatMessage(messages::WakeMapNotEntered, map, entered.error().message));
  }
}

} // namespace dwe::app
