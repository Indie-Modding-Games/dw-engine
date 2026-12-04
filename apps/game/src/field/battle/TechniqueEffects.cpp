#include "field/battle/TechniqueEffects.hpp"

#include <dwe/assets/map_images.hpp>
#include <dwe/game/battle/effect_runner.hpp>
#include <dwe/render/map_camera.hpp>
#include <dwe/render/map_renderer.hpp>

#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "field/battle/BattleSpace.hpp"
#include "field/battle/BattleTypes.hpp"
#include "field/battle/EffectModels.hpp"
#include "field/battle/EffectSheets.hpp"
#include "field/battle/SceneEffect.hpp"
#include "field/scene/FieldCore.hpp"

namespace dwe::app {

namespace {

using game::battle::EffectBlend;
using game::battle::EffectCloud;
using game::battle::EffectFlash;
using game::battle::EffectMatrix;
using game::battle::EffectModel;
using game::battle::EffectSprite;
using game::battle::EffectStreak;
// 4096 is 1 in the console's matrices; 128 is 1 in its colours.
constexpr float MatrixOne = 4096.0F;
constexpr float ColorOne = 128.0F;
// battle_effect.c: BTL_renderProjectedSprite scales the sprite by (scale * VIEWPORT_DISTANCE << 5)
// over the depth / 4, so a texel is scale / 32 world units wide whatever the depth.
constexpr float SpriteScaleUnit = 32.0F;
// GsSPRITE rotate: 4096 per degree, which the scripts give in degrees.
constexpr float DegreesPerHalfTurn = 180.0F;
// A line's colour bytes are its colour (drawLine2P: no texture to tint).
constexpr float ByteOne = 255.0F;
// The common effect sheet (ETCDAT/DEFEFF.TIM at 768, 384 of the console's VRAM) and the glow of
// effect_common.c: renderFXParticle on it: u 0, v 160 of the page at 768, 256, CLUT row 489.
constexpr std::string_view CommonSheet = "texture/etcdat/defeff";
constexpr std::int32_t GlowPalette = 1;
constexpr glm::vec2 GlowTexel{0.0F, 32.0F};
constexpr float GlowTexels = 15.0F;
// efe.c: CLOUD_FX_SPRITE: 32 x 32 texels of the same page at v 128 (the sheet's top row), CLUT row
// 488, centred; renderSprite scales it by scale * VIEWPORT_DISTANCE / depth, so it is 32 * scale /
// 4096 world units wide whatever the depth.
constexpr std::int32_t CloudPalette = 0;
constexpr float CloudTexels = 32.0F;
constexpr std::int32_t FlashQuarter = 64;
// renderParticleFlash: half side (scale * 63 >> 10) + 1 pixels, with scale = focal * size * 10 /
// depth + swell; nothing from 0x8000 on, nor sorted at 0x20 or less or from 0x1000 on.
constexpr std::int32_t FlashSizeScale = 10;
constexpr std::int32_t FlashScaleShift = 10;
constexpr std::int32_t FlashScaleLimit = 0x8000;
constexpr std::int32_t FlashNearestOrder = 0x20;
constexpr std::int32_t FlashFarOrder = 0x1000;
constexpr std::int32_t OrderShift = 4;
// A console transform's rotation and scale in the world's axes: F M F, F = diag(1, -1, -1).
glm::mat4 worldRotation(const EffectMatrix& m) {
  std::array<std::array<float, 3>, 3> unit{};
  for (std::size_t row = 0; row < 3; ++row) {
    for (std::size_t column = 0; column < 3; ++column) {
      unit.at(row).at(column) = static_cast<float>(m.m.at(row).at(column)) / MatrixOne;
    }
  }
  return worldAxes(unit);
}
assets::SpriteBlend spriteBlendOf(EffectBlend blend) {
  switch (blend) {
  case EffectBlend::Average:
    return assets::SpriteBlend::Average;
  case EffectBlend::Add:
    return assets::SpriteBlend::Add;
  case EffectBlend::Subtract:
    return assets::SpriteBlend::Subtract;
  case EffectBlend::AddQuarter:
    return assets::SpriteBlend::AddQuarter;
  case EffectBlend::Opaque:
    break;
  }
  return assets::SpriteBlend::Opaque;
}

} // namespace

void TechniqueEffects::setEffects(std::vector<SceneEffect> effects, std::uint64_t frame) {
  if (frame != state_.effectsFrame) {
    // Only the frame right after the last glides from it (not a new battle's first).
    const bool next = frame == state_.effectsFrame + 1;
    state_.effectsFrame = frame;
    state_.effectsFrom = std::exchange(state_.effectsTo, std::move(effects));
    if (!next) {
      state_.effectsFrom.clear();
    }
    state_.effectsSeconds = 0.0;
  } else {
    state_.effectsTo = std::move(effects);
  }
}

void TechniqueEffects::addEffectBillboards(std::vector<render::MapBillboard>& billboards) {
  for (const SceneEffect& effect : state_.effects) {
    if (const auto* streak = std::get_if<EffectStreak>(&effect.shape)) {
      addEffectStreak(*streak, billboards);
      continue;
    }
    if (const auto* cloud = std::get_if<EffectCloud>(&effect.shape)) {
      addEffectCloud(*cloud, billboards);
      continue;
    }
    if (const auto* flash = std::get_if<EffectFlash>(&effect.shape)) {
      addEffectFlash(*flash, billboards);
      continue;
    }
    const auto* sprite = std::get_if<EffectSprite>(&effect.shape);
    if (sprite == nullptr || sprite->width <= 0 || sprite->height <= 0) {
      continue;
    }
    const std::optional<std::size_t> texture =
        effectSheets_.effectTexture(effect.move, sprite->clutRow, effect.palettes);
    if (!texture) {
      continue;
    }
    const glm::vec2 texels{static_cast<float>(sprite->width), static_cast<float>(sprite->height)};
    billboards.push_back({.centre = effectToWorld(sprite->position),
                          .size = {texels.x * static_cast<float>(sprite->scaleX) / SpriteScaleUnit,
                                   texels.y * static_cast<float>(sprite->scaleY) / SpriteScaleUnit},
                          .flat = false,
                          .texture = *texture,
                          .texel = {static_cast<float>(sprite->u), static_cast<float>(sprite->v)},
                          .texels = texels,
                          .blend = spriteBlendOf(sprite->blend),
                          .color = glm::vec3{static_cast<float>(sprite->color.x),
                                             static_cast<float>(sprite->color.y),
                                             static_cast<float>(sprite->color.z)} /
                                   ColorOne,
                          .pivot = glm::vec2{static_cast<float>(sprite->pivotX),
                                             static_cast<float>(sprite->pivotY)} /
                                   texels,
                          .turn = static_cast<float>(sprite->rotate) * std::numbers::pi_v<float> /
                                  DegreesPerHalfTurn});
  }
}

// battle_effect.c: BTL_drawTMD: one object of the effect's model with the instance's transform.
// Each object is a joint of the model's skin at the origin: the drawn one takes the transform, the
// others fold to nothing.
void TechniqueEffects::submitEffectModels() {
  std::vector<glm::mat4> joints;
  for (const SceneEffect& effect : state_.effects) {
    const auto* model = std::get_if<EffectModel>(&effect.shape);
    if (model == nullptr) {
      continue;
    }
    const EffectModelEntry* entry = effectModels_.effectModel(effect.move, effect.palettes);
    if (entry == nullptr || model->object < 0 ||
        static_cast<std::size_t>(model->object) >= entry->joints) {
      continue;
    }
    joints.assign(entry->joints, glm::mat4{0.0F});
    joints[static_cast<std::size_t>(model->object)] = worldRotation(model->transform);
    const glm::vec3 color = model->color ? glm::vec3{static_cast<float>(model->color->x),
                                                     static_cast<float>(model->color->y),
                                                     static_cast<float>(model->color->z)} /
                                               ColorOne
                                         : glm::vec3{1.0F};
    core_.models->submit(
        {.model = entry->handle,
         .world = glm::translate(glm::mat4{1.0F}, effectToWorld(model->transform.t)),
         .joints = joints,
         .tint = glm::vec4{color, 1.0F},
         .texelOffset = {static_cast<float>(model->uOffset), static_cast<float>(model->vOffset)}});
  }
}

// battle_effect.c: BTL_renderParticleEmitters: a glowing particle near the camera is the common
// glow (effect_common.c: renderFXParticle: DEFEFF's 15 x 15 texels at 0, 32 with its second
// palette row, added); any other is a one-pixel line (drawLine2P). A line is a billboard on its
// middle, as long and as turned as the two ends fall on the background, one original pixel thick.
void TechniqueEffects::addEffectStreak(const EffectStreak& streak,
                                       std::vector<render::MapBillboard>& billboards) {
  const render::MapCamera& camera = core_.mapRenderer->camera();
  const glm::vec3 from = effectToWorld(streak.from);
  const glm::vec3 to = effectToWorld(streak.to);
  const std::optional<render::BackgroundPoint> start = camera.projectToBackground(from);
  const std::optional<render::BackgroundPoint> end = camera.projectToBackground(to);
  if (!start || !end) {
    return;
  }
  const glm::vec3 color{static_cast<float>(streak.color.x), static_cast<float>(streak.color.y),
                        static_cast<float>(streak.color.z)};
  if (streak.glows && start->viewDepth < static_cast<float>(game::battle::StreakGlowDepth)) {
    const std::optional<std::size_t> glow =
        effectSheets_.sheetTexture(std::string{CommonSheet}, GlowPalette);
    if (!glow) {
      return;
    }
    billboards.push_back({.centre = from,
                          .size = glm::vec2{static_cast<float>(game::battle::StreakGlowSize)},
                          .flat = false,
                          .texture = *glow,
                          .texel = GlowTexel,
                          .texels = glm::vec2{GlowTexels},
                          .blend = assets::SpriteBlend::Add,
                          .color = color / ColorOne});
    return;
  }
  const std::optional<std::size_t> plain = effectSheets_.plainTexture();
  if (!plain) {
    return;
  }
  const glm::vec2 across = end->pixel - start->pixel;
  const float pixels = std::max(glm::length(across), 1.0F);
  const glm::vec3 middle = (from + to) * 0.5F;
  const float unitsPerPixel = camera.viewDepth(middle) / camera.desc().focalLength;
  billboards.push_back({.centre = middle,
                        .size = glm::vec2{pixels, 1.0F} * unitsPerPixel,
                        .flat = false,
                        .texture = *plain,
                        .texel = glm::vec2{0.0F},
                        .texels = glm::vec2{1.0F},
                        .blend = assets::SpriteBlend::Opaque,
                        .color = color / ByteOne,
                        .turn = std::atan2(across.y, across.x)});
}

// efe.c: renderCloudFX: a puff of the common sheet, added, its grey shade the tint.
void TechniqueEffects::addEffectCloud(const EffectCloud& cloud,
                                      std::vector<render::MapBillboard>& billboards) {
  const std::optional<std::size_t> texture =
      effectSheets_.sheetTexture(std::string{CommonSheet}, CloudPalette);
  if (!texture) {
    return;
  }
  const float side = CloudTexels * static_cast<float>(cloud.scale) / MatrixOne;
  billboards.push_back({.centre = effectToWorld(cloud.position),
                        .size = glm::vec2{side},
                        .flat = false,
                        .texture = *texture,
                        .texel = glm::vec2{static_cast<float>(cloud.u), 0.0F},
                        .texels = glm::vec2{CloudTexels},
                        .blend = assets::SpriteBlend::Add,
                        .color = glm::vec3{static_cast<float>(cloud.shade)} / ColorOne});
}

// efe.c: renderEFEFlash, renderParticleFlash: the glow's size on the screen comes from the true
// depth; a fixed depth only sorts it (in front of nearly everything), so the billboard moves along
// its view ray to that depth, scaled to keep its size on the screen.
void TechniqueEffects::addEffectFlash(const EffectFlash& flash,
                                      std::vector<render::MapBillboard>& billboards) {
  const render::MapCamera& camera = core_.mapRenderer->camera();
  const glm::vec3 at = effectToWorld(flash.position);
  const float depth = camera.viewDepth(at);
  if (depth < 1.0F) {
    return;
  }
  const auto originalDepth = static_cast<std::int64_t>(depth);
  const std::int64_t scale = (static_cast<std::int64_t>(camera.desc().focalLength) * flash.size *
                              FlashSizeScale / originalDepth) +
                             flash.bump;
  const std::int64_t order =
      flash.fixedDepth > 0 ? flash.fixedDepth : (originalDepth >> OrderShift);
  if (scale >= FlashScaleLimit || order <= FlashNearestOrder || order >= FlashFarOrder) {
    return;
  }
  const std::int64_t half = ((scale * (FlashQuarter - 1)) >> FlashScaleShift) + 1;
  if (half <= 1) {
    return;
  }
  const std::optional<std::size_t> texture = effectSheets_.flashTexture(flash.u);
  if (!texture) {
    return;
  }
  const float placed = flash.fixedDepth > 0 ? static_cast<float>(order << OrderShift) : depth;
  const glm::vec3 eye{glm::inverse(camera.view())[3]};
  const glm::vec3 centre = eye + ((at - eye) * (placed / depth));
  const float side = 2.0F * static_cast<float>(half) * placed / camera.desc().focalLength;
  billboards.push_back(
      {.centre = centre,
       .size = glm::vec2{side},
       .flat = false,
       .texture = *texture,
       .texel = glm::vec2{0.0F},
       .texels = glm::vec2{static_cast<float>(2 * FlashQuarter)},
       .blend = spriteBlendOf(flash.blend),
       .color = glm::vec3{static_cast<float>(flash.color.x), static_cast<float>(flash.color.y),
                          static_cast<float>(flash.color.z)} /
                ColorOne});
}

} // namespace dwe::app
