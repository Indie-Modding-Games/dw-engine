#include "battle/BattleVisualModels.hpp"

#include <BattleTypes.hpp>
#include <EvolutionPrims.hpp>
#include <FieldActor.hpp>
#include <MapImages.hpp>
#include <MapRenderer.hpp>

#include <glm/common.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "actors/ActorPoses.hpp"
#include "actors/FieldCast.hpp"
#include "battle/BattleGlide.hpp"
#include "battle/BattleSpace.hpp"
#include "battle/BattleVisuals.hpp"
#include "battle/EffectModels.hpp"
#include "battle/EffectSheets.hpp"
#include "scene/FieldCore.hpp"

namespace dwe::app {

namespace {

using game::battle::StatusVisuals;
constexpr float One = 4096.0F;
constexpr float SineTurn = 512.0F;
constexpr float ColorOne = 128.0F;
constexpr float SubUnit = 16.0F;
using Matrix3 = ConsoleMatrix;

// The console's MATRIX of RotMatrix (Rx · Ry · Rz, 4096 a turn) and ScaleMatrix (columns times the
// scale), as a world matrix: F M F with F = diag(1, -1, -1).
glm::mat4 consoleTransform(glm::vec3 angles, glm::vec3 scale) {
  const Matrix3 m =
      matrixProduct(matrixProduct(rotationAbout(angles.x, 0), rotationAbout(angles.y, 1)),
                    rotationAbout(angles.z, 2));
  const std::array<float, 3> by{scale.x, scale.y, scale.z};
  Matrix3 scaled{};
  for (std::size_t row = 0; row < 3; ++row) {
    for (std::size_t column = 0; column < 3; ++column) {
      scaled.at(row).at(column) = m.at(row).at(column) * by.at(column);
    }
  }
  return worldAxes(scaled);
}
// math.c: _sin and _cos, 512 a turn.
float sine512(std::int32_t angle) {
  return std::sin(static_cast<float>(angle) * 2.0F * std::numbers::pi_v<float> / SineTurn);
}
float cosine512(std::int32_t angle) {
  return std::cos(static_cast<float>(angle) * 2.0F * std::numbers::pi_v<float> / SineTurn);
}
// BTL_initializeFinisherAuraModel: model/etcdat/ex (ETCDAT/EX.TMD, the battle overlay's copy at
// 0x80053800); BTL_setTMDObjectColor gives objects 0 to 2 and 4 the grey 0x3C and object 3 0x5A
// (BTL_D_8007380C, BTL_D_8007381C) where the file has 0x80.
constexpr std::string_view AuraModel = "model/etcdat/ex";
constexpr float AuraGrey = 0x3C / ColorOne;
constexpr float AuraCoreGrey = 0x5A / ColorOne;
// The hue of a wild enemy's evolution aura (an engine addition).
constexpr float AuraGreenRed = 0.35F;
constexpr float AuraGreenBlue = 0.45F;
constexpr std::array<std::size_t, 3> AuraObjects{0, 1, 2};
constexpr std::size_t AuraCore = 3;
constexpr std::size_t AuraRing = 4;
constexpr float AuraRingWiden = 1.4F;
// BTL_renderFinisherAura: the width grows over 10 frames by 1 - cos, the height over 5; the
// height sways 15 % at a 0x200 of _sin each 0x10 frames; a radius of 150 and a height of 350 are
// the model's size.
constexpr std::int32_t AuraWidenFrames = 10;
constexpr std::int32_t AuraWidenAngle = 0x80;
constexpr float AuraWidenScale = 0xB34;
constexpr float AuraWidenFrom = 0x4CC;
constexpr std::int32_t AuraRiseFrames = 5;
constexpr std::int32_t AuraSwayTurn = 0x200;
constexpr std::int32_t AuraSwayFrames = 0x10;
constexpr float AuraSwayKept = 0.85F;
constexpr float AuraSway = 0.15F;
constexpr float AuraRadius = 150.0F;
constexpr float AuraHeight = 350.0F;
// model/etcdat/defeff (ETCDAT/DEFEFF.TMD, BUFF_MODEL): the disk is object 5, its palette row 491
// on even frames and 492 on odd ones (morphBuffModel: 0x7ACC, 0x7B0C); the rings are objects
// 3, 0, 1, 2, 4 (BTL_BUFF_RING_OBJECTS), each one tenth larger than the last and turned within it.
constexpr std::string_view BuffModel = "model/etcdat/defeff";
constexpr std::size_t DiskObject = 5;
constexpr std::uint32_t DiskRow = 491;
constexpr std::int32_t DiskOtherPalette = 4;
constexpr std::array<std::size_t, StatusVisuals::BuffRingCount> RingObjects{3, 0, 1, 2, 4};
constexpr float RingGrowth = 10.0F;
constexpr std::string_view CommonSheet = "texture/etcdat/defeff";
constexpr std::int32_t GlowPalette = 1;
constexpr glm::vec2 GlowTexel{0.0F, 32.0F};
constexpr float GlowTexels = 15.0F;
// BTL_renderItemParticles: renderFXParticle(pos, 0x14, brightness >> 4).
constexpr float ItemGlowSize = 0x14;

} // namespace

void BattleVisualModels::submitBattleVisualModels() {
  if (!battleVisualsState_.statusVisuals) {
    return;
  }
  submitAuras();
  submitBuffDisk();
  submitBuffRings();
}

// One object of the model (its joint) placed by `transform` at `at`, the others hidden.
void BattleVisualModels::submitObjects(
    const EffectModelEntry& entry, glm::vec3 at,
    const std::vector<std::pair<std::size_t, glm::mat4>>& objects, glm::vec3 tint) {
  if (entry.joints == 0) {
    return;
  }
  joints_.assign(entry.joints, glm::mat4{0.0F});
  for (const auto& [object, transform] : objects) {
    if (object < joints_.size()) {
      joints_.at(object) = transform;
    }
  }
  core_.models->submit({.model = entry.handle,
                        .world = glm::translate(glm::mat4{1.0F}, at),
                        .joints = joints_,
                        .tint = glm::vec4{tint, 1.0F}});
}

void BattleVisualModels::submitAuras() {
  // BTL_renderFinisherAura.
  if (const EffectModelEntry* model = effectModels_.statusModel(AuraModel)) {
    for (const auto& aura : battleVisualsState_.statusVisuals->finisherAuras()) {
      const std::optional<StatusAnchor> anchor =
          aura ? battleVisuals_.statusAnchor(aura->fighter) : std::nullopt;
      if (!anchor) {
        continue;
      }
      const std::int32_t frame = aura->frame;
      float width = One;
      if (frame < AuraWidenFrames) {
        const std::int32_t angle = originalLerp(0, AuraWidenAngle, 0, AuraWidenFrames - 1, frame);
        width = ((One - (cosine512(angle) * One)) * AuraWidenScale / One) + AuraWidenFrom;
      }
      width = width * static_cast<float>(anchor->body.radius) / AuraRadius / One;
      float height = frame < AuraRiseFrames ? static_cast<float>(frame) * One / 4.0F : One;
      height = height * static_cast<float>(anchor->body.height) / AuraHeight / One;
      const std::int32_t sway = originalLerp(0, AuraSwayTurn, 0, AuraSwayFrames, frame);
      height = (height * AuraSwayKept) + (height * AuraSway * sine512(sway));
      const glm::mat4 scale = consoleTransform({}, {width, height, width});
      const std::size_t shell = AuraObjects.at(static_cast<std::size_t>(frame / 2 % 3));
      const glm::mat4 ring =
          consoleTransform({0.0F, static_cast<float>(aura->spin), 0.0F},
                           {width * AuraRingWiden, height, width * AuraRingWiden});
      const glm::vec3 hue = aura->tint == game::battle::AuraTint::Green
                                ? glm::vec3{AuraGreenRed, 1.0F, AuraGreenBlue}
                                : glm::vec3{1.0F};
      submitObjects(*model, anchor->feet, {{shell, scale}, {AuraRing, ring}}, hue * AuraGrey);
      submitObjects(*model, anchor->feet, {{AuraCore, scale}}, hue * AuraCoreGrey);
    }
  }
}

void BattleVisualModels::submitBuffDisk() {
  // BTL_renderBuffDisk: on the fighter's feet as it stands now.
  if (const auto& disk = battleVisualsState_.statusVisuals->buffDisk()) {
    const bool odd = ((battleVisualsState_.statusVisuals->frames() - 1) & 1) != 0;
    const EffectModelEntry* model =
        odd ? effectModels_.repaintedStatusModel(BuffModel, DiskRow, CommonSheet, DiskOtherPalette)
            : effectModels_.statusModel(BuffModel);
    const std::optional<StatusAnchor> anchor = battleVisuals_.statusAnchor(disk->fighter);
    // Smooth motion: its size and turn between the last frame's and this one's
    // (battle_glide.hpp).
    const StatusVisuals* last = battleVisuals_.lastStatusFrame();
    const StatusVisuals::BuffDisk* before = last != nullptr && last->buffDisk() &&
                                                    last->buffDisk()->fighter == disk->fighter &&
                                                    last->buffDisk()->frame + 1 == disk->frame
                                                ? &*last->buffDisk()
                                                : nullptr;
    const auto mixed = [before, this](std::int32_t was, std::int32_t is) {
      return before != nullptr ? between(static_cast<float>(was), static_cast<float>(is),
                                         battleVisualsState_.visualsProgress)
                               : static_cast<float>(is);
    };
    if (model != nullptr && anchor) {
      const float across = mixed(before ? before->scaleXZ : 0, disk->scaleXZ) / One;
      const float up = mixed(before ? before->scaleY : 0, disk->scaleY) / One;
      submitObjects(
          *model, anchor->feet,
          {{DiskObject,
            consoleTransform({0.0F, mixed(before ? before->rotationY : 0, disk->rotationY), 0.0F},
                             {across, up, across})}},
          1.0F);
    }
  }
}

void BattleVisualModels::submitBuffRings() {
  // BTL_renderBuffRings: each ring within the last (GsCOORDINATE2 super), on the second node.
  if (const auto& rings = battleVisualsState_.statusVisuals->buffRings();
      rings && rings->frame < StatusVisuals::BuffRingsShownFrames) {
    const EffectModelEntry* model = effectModels_.statusModel(BuffModel);
    const std::optional<StatusAnchor> anchor = battleVisuals_.statusAnchor(rings->fighter);
    const std::optional<glm::vec3> node =
        ringNodePoint(cast_, actorPoses_, battleVisualsState_, rings->fighter);
    if (model != nullptr && anchor && node) {
      std::vector<std::pair<std::size_t, glm::mat4>> objects;
      glm::mat4 within{1.0F};
      for (std::size_t j = 0; j < RingObjects.size(); ++j) {
        const float scale = static_cast<float>(rings->scale) *
                            (static_cast<float>(j) + RingGrowth) / RingGrowth / One;
        const auto& turn = rings->rotations.at(j);
        within = within *
                 consoleTransform({static_cast<float>(turn[0]), 0.0F, static_cast<float>(turn[1])},
                                  glm::vec3{scale});
        objects.emplace_back(RingObjects.at(j), within);
      }
      submitObjects(*model, *node, objects, 1.0F);
    }
  }
}

void BattleVisualModels::addBattleVisualBillboards(std::vector<render::MapBillboard>& billboards) {
  if (!battleVisualsState_.statusVisuals) {
    return;
  }
  const std::optional<std::size_t> glow =
      effectSheets_.sheetTexture(std::string{CommonSheet}, GlowPalette);
  if (!glow) {
    return;
  }
  // BTL_renderItemParticles: every glow in the first one's brightness, where the item landed.
  // Smooth motion: each glow between its last frame's place and this one's (battle_glide.hpp).
  const StatusVisuals* last = battleVisuals_.lastStatusFrame();
  const auto& bursts = battleVisualsState_.statusVisuals->itemBursts();
  for (std::size_t index = 0; index < bursts.size(); ++index) {
    const auto& burst = bursts.at(index);
    if (!burst) {
      continue;
    }
    const StatusVisuals::ItemBurst* before = lastFramesOf(
        last ? &last->itemBursts() : nullptr, index, *burst, [](const auto& was, const auto& is) {
          return was.fighter == is.fighter && was.origin == is.origin && was.timer == is.timer + 1;
        });
    const std::optional<StatusAnchor> anchor = battleVisuals_.statusAnchor(burst->fighter);
    const float feet = anchor ? anchor->feet.y : 0.0F;
    const float grey = static_cast<float>(burst->particles.front().brightness >> 4) / ColorOne;
    for (std::size_t k = 0; k < burst->particles.size(); ++k) {
      const StatusVisuals::ItemParticle& particle = burst->particles.at(k);
      if (particle.life < 0) {
        continue;
      }
      glm::vec3 position = statusVector(particle.position);
      if (before != nullptr && before->particles.at(k).life == particle.life + 1) {
        position = glm::mix(statusVector(before->particles.at(k).position), position,
                            battleVisualsState_.visualsProgress);
      }
      const glm::vec3 offset = flipToWorld(position / SubUnit);
      billboards.push_back({.centre = glm::vec3{static_cast<float>(burst->origin.x), feet,
                                                static_cast<float>(burst->origin.z)} +
                                      offset,
                            .size = glm::vec2{ItemGlowSize},
                            .flat = false,
                            .texture = *glow,
                            .texel = GlowTexel,
                            .texels = glm::vec2{GlowTexels},
                            .blend = assets::SpriteBlend::Add,
                            .color = glm::vec3{grey}});
    }
  }
}

} // namespace dwe::app
