#include "field/battle/BattleVisualPrims.hpp"

#include <dwe/render/map_camera.hpp>
#include <dwe/rhi/bindless.hpp>

#include <glm/common.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "field/actors/ActorPoses.hpp"
#include "field/actors/FieldActor.hpp"
#include "field/actors/FieldCast.hpp"
#include "field/battle/BattleSpace.hpp"
#include "field/battle/BattleTypes.hpp"
#include "field/battle/BattleVisuals.hpp"
#include "field/effects/SceneImages.hpp"
#include "field/scene/CameraFrame.hpp"
#include "field/scene/FieldCore.hpp"
#include "scene_prims.hpp"

namespace dwe::app {

namespace {

using game::battle::StatusVisuals;
constexpr float One = 4096.0F;
constexpr float ColorOne = 128.0F;
constexpr float AuraRadius = 150.0F;
// BTL_FINISHER_AURA_COLOR, fading over the sparks' 7 frames.
constexpr glm::vec3 AuraSparkColor{0xCC, 0xA8, 0x28};
// The DEFEFF sheet with its palette 1 (row 489): the common glow (15 x 15 at 0, 32), the sparks'
// 7 x 7 at 48, 40 (BTL_renderFinisherAuraSpark, BTL_renderBuffRingsSpark) and the trails' 47 x 7
// at 48, 32 (BTL_renderBuffTrails), all added.
constexpr std::string_view SparkSheet = "texture/etcdat/defeff?palette=1";
constexpr std::string_view CommonSheet = "texture/etcdat/defeff";
constexpr glm::vec2 SheetSize{256.0F, 48.0F};
constexpr std::array<glm::vec2, 3> SparkTexels{{{0x30, 0x28}, {0x37, 0x28}, {0x30, 0x2F}}};
constexpr std::array<glm::vec2, 4> TrailTexels{
    {{0x5F, 0x20}, {0x5F, 0x27}, {0x30, 0x20}, {0x30, 0x27}}};
// BTL_renderBuffTrails: (200, 255, 180) at a full life of 8.
constexpr glm::vec3 TrailColor{200.0F, 255.0F, 180.0F};
constexpr float TrailLife = 8.0F;
// BTL_renderAuraProjectile: the shot's card (BTL_AURA_PROJECTILE_VERTEX_0..3: 50 each way) and its
// texels: 7 x 7 from (column + 0x60, 0xA0 - 0x80) of DEFEFF with its palette 4.
constexpr float ShotHalfSide = 50.0F;
constexpr float ShotColumnBase = 0x60;
constexpr float ShotTexelRow = 0x20;
constexpr float ShotTexels = 7.0F;
constexpr std::size_t ShotPalette = 4;

} // namespace

// A spark of the sheet: the centre and its two corners scaled by `scale` (4096 is 1), added.
struct SparkPainter {
  std::vector<ScenePrim>& prims;
  ScenePrimFrame frame;
  rhi::TextureId sheet;

  void add(glm::vec3 centre, const StatusVisuals::SparkPair& pair, float scale,
           glm::vec3 color) const {
    ScenePrim prim{.shape = ScenePrim::Shape::Triangle,
                   .color = glm::vec4{color / ColorOne, 1.0F},
                   .texture = sheet,
                   .blend = ScenePrimBlend::Additive};
    const std::array<glm::vec3, 3> points{
        centre, centre + flipToWorld(statusVector(pair.first) * scale / One),
        centre + flipToWorld(statusVector(pair.second) * scale / One)};
    for (std::size_t i = 0; i < points.size(); ++i) {
      prim.corners.at(i) = {.clip = frame.clip(points.at(i)), .uv = SparkTexels.at(i) / SheetSize};
    }
    prims.push_back(prim);
  }
};

void BattleVisualPrims::addBattleVisualPrims(std::vector<ScenePrim>& prims) {
  if (!battleVisualsState_.statusVisuals) {
    return;
  }
  const std::optional<rhi::TextureId> sheet = sceneImages_.sceneImage(SparkSheet);
  if (!sheet) {
    return;
  }
  const render::MapCamera& camera = core_.mapRenderer->camera();
  const SparkPainter spark{.prims = prims, .frame = cameraFrame(camera), .sheet = *sheet};
  addAuraSparks(spark);
  addRingSparks(spark);
  addTrails(prims, spark.frame, *sheet);
}

void BattleVisualPrims::addAuraSparks(const SparkPainter& spark) {
  // BTL_renderFinisherAura: ten sparks from the feet over the first 7 frames.
  for (const auto& aura : battleVisualsState_.statusVisuals->finisherAuras()) {
    const std::optional<StatusAnchor> anchor =
        aura ? battleVisuals_.statusAnchor(aura->fighter) : std::nullopt;
    if (!anchor || aura->frame >= StatusVisuals::FinisherSparkFrames) {
      continue;
    }
    const auto sparkFrames = static_cast<float>(StatusVisuals::FinisherSparkFrames);
    const auto frameNow = static_cast<float>(aura->frame);
    const float scale = std::floor(frameNow * One / sparkFrames) *
                        static_cast<float>(anchor->body.radius) / AuraRadius;
    const glm::vec3 color = glm::floor(AuraSparkColor * (sparkFrames - frameNow) / sparkFrames);
    for (const StatusVisuals::SparkPair& pair :
         battleVisualsState_.statusVisuals->finisherSparks()) {
      spark.add(anchor->feet, pair, scale, color);
    }
  }
}

void BattleVisualPrims::addRingSparks(const SparkPainter& spark) {
  // BTL_renderBuffRings: after the rings, 16 sparks from the second node that spread and fade.
  if (const auto& rings = battleVisualsState_.statusVisuals->buffRings();
      rings && rings->frame >= StatusVisuals::BuffRingsShownFrames && rings->target != 0) {
    const std::optional<glm::vec3> node =
        ringNodePoint(cast_, actorPoses_, battleVisualsState_, rings->fighter);
    if (node) {
      const std::int32_t spread =
          originalLerp(0, rings->target, StatusVisuals::BuffRingsShownFrames,
                       StatusVisuals::BuffRingsFrames, rings->frame);
      const auto left = static_cast<float>(rings->target - spread);
      const glm::vec3 color = glm::floor(statusVector(StatusVisuals::ringColor(rings->kind)) *
                                         left / static_cast<float>(rings->target));
      for (const StatusVisuals::SparkPair& pair : battleVisualsState_.statusVisuals->ringSparks()) {
        spark.add(*node, pair, static_cast<float>(spread), color);
      }
    }
  }
}

void BattleVisualPrims::addTrails(std::vector<ScenePrim>& prims, const ScenePrimFrame& frame,
                                  rhi::TextureId sheet) {
  // BTL_renderBuffTrails: the streaks still alive, fading with their life, over the feet.
  // Smooth motion: each rising between its last frame's corners and this one's
  // (battle_glide.hpp).
  const auto& trails = battleVisualsState_.statusVisuals->buffTrails();
  if (!trails) {
    return;
  }
  const std::optional<StatusAnchor> anchor = battleVisuals_.statusAnchor(trails->fighter);
  const float ground = anchor ? anchor->feet.y : 0.0F;
  const StatusVisuals* last = battleVisuals_.lastStatusFrame();
  const StatusVisuals::BuffTrails* before =
      last != nullptr && last->buffTrails() && last->buffTrails()->fighter == trails->fighter
          ? &*last->buffTrails()
          : nullptr;
  for (std::size_t k = 0; k < trails->trails.size(); ++k) {
    const StatusVisuals::BuffTrail& trail = trails->trails.at(k);
    if (trail.life <= 0) {
      continue;
    }
    const StatusVisuals::BuffTrail* was =
        before != nullptr && before->trails.at(k).life == trail.life + 1 ? &before->trails.at(k)
                                                                         : nullptr;
    const glm::vec3 color = glm::floor(TrailColor * static_cast<float>(trail.life) / TrailLife);
    ScenePrim prim{.shape = ScenePrim::Shape::Quad,
                   .color = glm::vec4{color / ColorOne, 1.0F},
                   .texture = sheet,
                   .blend = ScenePrimBlend::Additive};
    for (std::size_t i = 0; i < prim.corners.size(); ++i) {
      glm::vec3 corner = statusVector(trail.corners.at(i));
      if (was != nullptr) {
        corner =
            glm::mix(statusVector(was->corners.at(i)), corner, battleVisualsState_.visualsProgress);
      }
      prim.corners.at(i) = {.clip = frame.clip({corner.x, ground + corner.y, corner.z}),
                            .uv = TrailTexels.at(i) / SheetSize};
    }
    prims.push_back(prim);
  }
}

// BTL_renderAuraProjectile: a 100 x 100 card standing along the way the shot flies, its texture's
// left edge ahead and its top up: DEFEFF's 7 x 7 texels at (column + 0x60, 32) with palette 4
// (getClut(192, 492)), colour 0x80. The console's semi-transparency (code |= 2, additive) only
// mixes the palette's STP colours; the shots' white and dark texels are drawn whole.
void BattleVisualPrims::addFlattenedShotPrims(std::vector<ScenePrim>& prims) {
  if (battleVisualsState_.flattenedShots.empty()) {
    return;
  }
  const std::optional<rhi::TextureId> sheet = sceneImages_.stpSceneImage(CommonSheet, ShotPalette);
  if (!sheet) {
    return;
  }
  const ScenePrimFrame frame = cameraFrame(core_.mapRenderer->camera());
  for (const ShotSprite& shot : battleVisualsState_.flattenedShots) {
    // The shot keeps the height it left at, over the ground its shooter stands on.
    const std::optional<StatusAnchor> anchor = battleVisuals_.statusAnchor(shot.attacker);
    const float ground = anchor ? anchor->feet.y : 0.0F;
    const glm::vec3 centre{shot.at.x, ground + shot.height, shot.at.y};
    const glm::vec3 ahead = glm::vec3{shot.facing.x, 0.0F, shot.facing.y} * ShotHalfSide;
    const glm::vec3 up{0.0F, ShotHalfSide, 0.0F};
    const glm::vec2 texel{static_cast<float>(shot.column) + ShotColumnBase, ShotTexelRow};
    const glm::vec2 from = texel / SheetSize;
    const glm::vec2 to = (texel + glm::vec2{ShotTexels}) / SheetSize;
    ScenePrim prim{.shape = ScenePrim::Shape::Quad,
                   .texture = *sheet,
                   .blend = ScenePrimBlend::Additive,
                   .stpMask = true};
    prim.corners[0] = {.clip = frame.clip(centre + up + ahead), .uv = from};
    prim.corners[1] = {.clip = frame.clip(centre + up - ahead), .uv = {to.x, from.y}};
    prim.corners[2] = {.clip = frame.clip(centre - up + ahead), .uv = {from.x, to.y}};
    prim.corners[3] = {.clip = frame.clip(centre - up - ahead), .uv = to};
    prims.push_back(prim);
  }
}

} // namespace dwe::app
