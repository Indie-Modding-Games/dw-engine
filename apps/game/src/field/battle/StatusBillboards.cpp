#include "field/battle/StatusBillboards.hpp"

#include <dwe/assets/asset_id.hpp>
#include <dwe/assets/image.hpp>
#include <dwe/assets/image_palettes.hpp>
#include <dwe/assets/indexed_image.hpp>
#include <dwe/assets/map_document.hpp>
#include <dwe/assets/map_images.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/error.hpp>
#include <dwe/core/log.hpp>
#include <dwe/core/yaml.hpp>
#include <dwe/game/battle/state.hpp>
#include <dwe/game/battle/status_visuals.hpp>
#include <dwe/render/map_camera.hpp>
#include <dwe/render/map_renderer.hpp>
#include <dwe/scene/components.hpp>

#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <numbers>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "field/actors/FieldActor.hpp"
#include "field/actors/FieldCast.hpp"
#include "field/battle/BattleGlide.hpp"
#include "field/battle/BattleSpace.hpp"
#include "field/battle/BattleTypes.hpp"
#include "field/battle/BattleVisuals.hpp"
#include "field/battle/EffectSheets.hpp"
#include "field/scene/FieldCore.hpp"

namespace dwe::app {

namespace {

using game::battle::StatusVisuals;
constexpr float One = 4096.0F;
constexpr float Percent = 100.0F;
// ETCDAT/FEEL_EF.TIM: the bubble's six frames, 16 x 16 from u 0x20 on row 48, palette 7, added
// (BTL_POISON_BUBBLE_SPRITE: attribute 0x50000000), the frame changing every 2 frames
// (BTL_POISON_BUBBLE_FRAME_U).
constexpr std::string_view BubbleImage = "texture/etcdat/feel_ef";
constexpr std::int32_t BubblePalette = 7;
constexpr glm::vec2 BubbleTexels{16.0F, 16.0F};
constexpr float BubbleRow = 48.0F;
constexpr float BubbleFirstU = 0x20;
constexpr std::int32_t BubbleFrameCount = 6;
constexpr float BubbleFrameWidth = 16.0F;
// renderSprite(..., 0x4EA4, 0x4EA4): scale 0x4EA4 * VIEWPORT_DISTANCE / depth, so a texel is
// 0x4EA4 / 4096 world units whatever the depth.
constexpr float BubbleTexelUnits = 0x4EA4 / One;
// It rises from 50 to 200 units over the condition point and sways 20 units across the screen,
// 0x500 of _sin (two and a half turns) over its 40 frames; drawn only between depths 0x200 and
// 0x10000.
constexpr float BubbleRiseFrom = 0x32;
constexpr float BubbleRiseTo = 0xC8;
constexpr float BubbleSwayTurn = 0x500;
constexpr float BubbleSway = 0x14;
constexpr float NearestDepth = 0x200;
constexpr float FarthestDepth = 0x10000;
// ETCDAT/BI_IN.TIM: the sign over the fighter at 113 % of its height, sprites of fixed size on
// screen (GsSortSprite, 1 texel a pixel), added: the stun mark (palette 0, 1 on odd frames of the
// flash) and the countdown, two big digits and two small ones of (duration - frame) * 100 / 20
// (BTL_STUN_DIGIT_SPRITE, BTL_STUN_SMALL_DIGIT_SPRITE, BTL_D_8007376C, BTL_D_80073790).
constexpr std::string_view SignImage = "texture/etcdat/bi_in";
constexpr float SignLift = 113.0F;
constexpr std::int32_t DigitPalette = 2;
struct SignSprite {
  glm::vec2 texel;
  glm::vec2 texels;
  glm::vec2 pivot;
};
constexpr SignSprite MarkLeft{.texel = {0, 0}, .texels = {40, 22}, .pivot = {20, 44}};
constexpr SignSprite MarkRight{.texel = {40, 0}, .texels = {12, 22}, .pivot = {6, 22}};
constexpr glm::vec2 BigDigit{8, 9};
constexpr float BigDigitRow = 55;
constexpr std::array<float, 2> BigDigitPivotX{14, 7};
constexpr float BigDigitPivotY = 38;
constexpr glm::vec2 SmallDigit{4, 7};
constexpr float SmallDigitRow = 22;
constexpr std::array<float, 2> SmallDigitPivotX{-2, -8};
constexpr float SmallDigitPivotY = 37;
constexpr std::int32_t CountdownPerFrame = 100;
constexpr std::int32_t CountdownFrames = 20;
constexpr float ShrinkTo = 0xCC;
// An image with a row of its CLUT, the colours with STP at SemiTransparentAlpha so an added sprite
// mixes them (colorFromOriginal), and how many of its texels make one of the original's (a skin's
// pack may hold it larger: the metadata keeps the original's width).
struct StatusImage {
  assets::Image image;
  float texelScale = 1.0F;
};
core::Result<StatusImage> statusImage(const assets::VirtualFileSystem& files,
                                      std::string_view image, std::int32_t palette) {
  auto sheet = readPalettedSheet(files, image, palette);
  if (!sheet) {
    return std::unexpected{sheet.error()};
  }
  float texelScale = 1.0F;
  if (auto root = core::parseYaml(sheet->meta)) {
    if (const core::YamlNode* width = root->find("width"); width != nullptr && width->isScalar()) {
      std::uint32_t original = 0;
      const std::string& text = width->text();
      const auto [last, error] = std::from_chars(text.data(), text.data() + text.size(), original);
      if (error == std::errc{} && original > 0) {
        texelScale = static_cast<float>(sheet->indexed.width) / static_cast<float>(original);
      }
    }
  }
  std::vector<assets::PaletteColor> colors;
  for (const std::uint16_t color : sheet->palette) {
    colors.push_back(assets::colorFromOriginal(color));
  }
  return StatusImage{.image = assets::applyPalette(sheet->indexed, colors),
                     .texelScale = texelScale};
}
// model.c: renderFlatDigimon: a flattened fighter is a 15 x 15 sprite of its own texture (u 0xE0
// or 0xF0, v 0x60 for the walking frames and 0x70 for the shot and the hurt one) in its CLUT's
// last row (clutPage + 0x3C0: black and white), on an upright card as tall and as wide as its
// species, along its facing, scaled as its body.
constexpr std::int32_t FlatPalette = 15;
constexpr float FlatFirstU = 0xE0;
constexpr float FlatSecondU = 0xF0;
constexpr float FlatWalkV = 0x60;
constexpr float FlatPoseV = 0x70;
constexpr glm::vec2 FlatTexels{15.0F, 15.0F};
constexpr std::string_view SpeciesTextureLeaf = "texture";

} // namespace

// What a stun's sign shows this frame: the countdown's value, the mark's flash and the shrink.
struct StunLook {
  std::int32_t value = 0;
  float scale = 1.0F;
  std::int32_t flash = 0;
};

namespace {

StunLook stunLookOf(const StatusVisuals::Stun& slot, const StatusVisuals::Stun* before,
                    float progress) {
  StunLook look;
  switch (slot.stage) {
  case StatusVisuals::StunStage::Countdown:
    look.value = (slot.duration - slot.frame) * CountdownPerFrame / CountdownFrames;
    break;
  case StatusVisuals::StunStage::Flash:
    look.flash = slot.frame % 2;
    break;
  case StatusVisuals::StunStage::Shrink:
    look.scale = frameLerp(One, ShrinkTo, static_cast<float>(StatusVisuals::StunShrinkFrames),
                           before != nullptr ? betweenFrames(before->frame, slot.frame, progress)
                                             : static_cast<float>(slot.frame)) /
                 One;
    break;
  }
  return look;
}

} // namespace

void StatusBillboards::addStatusBillboards(std::vector<render::MapBillboard>& billboards) {
  if (!battleVisualsState_.statusVisuals) {
    return;
  }
  const render::MapCamera& camera = core_.mapRenderer->camera();
  addBubbles(billboards, camera);
  addStuns(billboards, camera);
}

void StatusBillboards::addBubbles(std::vector<render::MapBillboard>& billboards,
                                  const render::MapCamera& camera) {
  const glm::mat4& view = camera.view();
  const glm::vec3 right{view[0][0], view[1][0], view[2][0]};
  // Smooth motion: each between the last frame's and this one's (battle_glide.hpp).
  const StatusVisuals* last = battleVisuals_.lastStatusFrame();
  const float progress = battleVisualsState_.visualsProgress;
  const auto& bubbles = battleVisualsState_.statusVisuals->bubbles();
  for (std::size_t index = 0; index < bubbles.size(); ++index) {
    const auto& slot = bubbles.at(index);
    if (!slot) {
      continue;
    }
    const std::optional<StatusAnchor> anchor = battleVisuals_.statusAnchor(slot->fighter);
    const std::optional<StatusTexture> texture = statusTexture(BubbleImage, BubblePalette);
    if (!anchor || !texture) {
      continue;
    }
    const StatusVisuals::Bubble* before = lastFramesOf(
        last ? &last->bubbles() : nullptr, index, *slot, [](const auto& was, const auto& is) {
          return was.fighter == is.fighter && was.offsetX == is.offsetX &&
                 was.offsetZ == is.offsetZ;
        });
    const float frame = before != nullptr ? betweenFrames(before->frame, slot->frame, progress)
                                          : static_cast<float>(slot->frame);
    const auto frames = static_cast<float>(StatusVisuals::BubbleFrames);
    const float sway =
        std::sin(sineRadiansOf(frameLerp(0.0F, BubbleSwayTurn, frames, frame))) * BubbleSway;
    const glm::vec3 centre = anchor->condition +
                             glm::vec3{static_cast<float>(slot->offsetX),
                                       frameLerp(BubbleRiseFrom, BubbleRiseTo, frames, frame),
                                       -static_cast<float>(slot->offsetZ)} +
                             (right * sway);
    const float depth = camera.viewDepth(centre);
    if (depth <= NearestDepth || depth >= FarthestDepth) {
      continue;
    }
    const float u = BubbleFirstU +
                    (BubbleFrameWidth * static_cast<float>((slot->frame >> 1) % BubbleFrameCount));
    billboards.push_back({.centre = centre,
                          .size = BubbleTexels * BubbleTexelUnits,
                          .flat = false,
                          .texture = texture->texture,
                          .texel = glm::vec2{u, BubbleRow} * texture->texelScale,
                          .texels = BubbleTexels * texture->texelScale,
                          .blend = assets::SpriteBlend::Add,
                          .color = glm::vec3{1.0F}});
  }
}

void StatusBillboards::addStuns(std::vector<render::MapBillboard>& billboards,
                                const render::MapCamera& camera) {
  // Smooth motion: each between the last frame's and this one's (battle_glide.hpp).
  const StatusVisuals* last = battleVisuals_.lastStatusFrame();
  const auto& stuns = battleVisualsState_.statusVisuals->stuns();
  for (std::size_t index = 0; index < stuns.size(); ++index) {
    const auto& slot = stuns.at(index);
    if (!slot) {
      continue;
    }
    const std::optional<StatusAnchor> anchor = battleVisuals_.statusAnchor(slot->fighter);
    if (!anchor) {
      continue;
    }
    const StatusVisuals::Stun* before = lastFramesOf(
        last ? &last->stuns() : nullptr, index, *slot, [](const auto& was, const auto& is) {
          return was.fighter == is.fighter && was.stage == is.stage;
        });
    addStun(billboards, camera, *anchor,
            stunLookOf(*slot, before, battleVisualsState_.visualsProgress));
  }
}

void StatusBillboards::addStun(std::vector<render::MapBillboard>& billboards,
                               const render::MapCamera& camera, const StatusAnchor& anchor,
                               const StunLook& look) {
  // The sign's height is the body's over the ground, not over the feet (pos.vy is set, not
  // added).
  const glm::vec3 centre{anchor.feet.x, static_cast<float>(anchor.body.height) * SignLift / Percent,
                         anchor.feet.z};
  const float depth = camera.viewDepth(centre);
  if (depth <= 0.0F) {
    return;
  }
  // One screen pixel of the original at that depth, in world units.
  const float pixel = depth / camera.desc().focalLength * look.scale;
  // GsSortSprite puts the last sorted first on its ordering-table slot: the mark is drawn under
  // the countdown, which goes a pixel nearer the camera so the depth test keeps that order.
  const glm::vec3 eye{glm::inverse(camera.view())[3]};
  const glm::vec3 nearer = glm::normalize(eye - centre) * pixel;
  const auto add = [&](std::int32_t palette, glm::vec2 texel, glm::vec2 texels, glm::vec2 pivot,
                       glm::vec3 at) {
    const std::optional<StatusTexture> texture = statusTexture(SignImage, palette);
    if (!texture) {
      return;
    }
    billboards.push_back({.centre = at,
                          .size = texels * pixel,
                          .flat = false,
                          .texture = texture->texture,
                          .texel = texel * texture->texelScale,
                          .texels = texels * texture->texelScale,
                          .blend = assets::SpriteBlend::Add,
                          .color = glm::vec3{1.0F},
                          .pivot = pivot / texels});
  };
  add(look.flash, MarkLeft.texel, MarkLeft.texels, MarkLeft.pivot, centre);
  add(look.flash, MarkRight.texel, MarkRight.texels, MarkRight.pivot, centre);
  constexpr std::int32_t Ten = 10;
  const std::array<std::int32_t, 2> big{look.value / 1000 % Ten, look.value / 100 % Ten};
  const std::array<std::int32_t, 2> small{look.value / Ten % Ten, look.value % Ten};
  for (std::size_t digit = 0; digit < 2; ++digit) {
    add(DigitPalette, {static_cast<float>(big.at(digit)) * BigDigit.x, BigDigitRow}, BigDigit,
        {BigDigitPivotX.at(digit), BigDigitPivotY}, centre + nearer);
  }
  for (std::size_t digit = 0; digit < 2; ++digit) {
    add(DigitPalette, {static_cast<float>(small.at(digit)) * SmallDigit.x, SmallDigitRow},
        SmallDigit, {SmallDigitPivotX.at(digit), SmallDigitPivotY}, centre + nearer);
  }
}

void StatusBillboards::addFlatFighterBillboards(std::vector<render::MapBillboard>& billboards) {
  for (const StatusBody& body : battleVisualsState_.statusBodies) {
    const FieldActor* actor = cast_.fighterActor(body.npc);
    if (actor == nullptr || !actor->fighter || !actor->fighter->flatSprite) {
      continue;
    }
    const std::string& model = actor->character.model.str();
    const std::size_t leaf = model.rfind('/');
    if (leaf == std::string::npos) {
      continue;
    }
    const std::string image = std::format("{}/{}", model.substr(0, leaf), SpeciesTextureLeaf);
    const std::optional<StatusTexture> texture = statusTexture(image, FlatPalette);
    if (!texture) {
      continue;
    }
    using game::battle::FlatSprite;
    const FlatSprite sprite = *actor->fighter->flatSprite;
    const float u =
        sprite == FlatSprite::Walk || sprite == FlatSprite::Shot ? FlatFirstU : FlatSecondU;
    const float v =
        sprite == FlatSprite::Walk || sprite == FlatSprite::WalkAlt ? FlatWalkV : FlatPoseV;
    const auto& transform = core_.world.registry().get<scene::Transform>(actor->entity);
    const glm::vec3 scale = actor->fighter->scale;
    const auto height = static_cast<float>(body.height);
    billboards.push_back(
        {.centre = transform.position + glm::vec3{0.0F, height * scale.y / 2.0F, 0.0F},
         .size = {height * scale.z, height * scale.y},
         .flat = false,
         .texture = texture->texture,
         .texel = glm::vec2{u, v} * texture->texelScale,
         .texels = FlatTexels * texture->texelScale,
         .blend = assets::SpriteBlend::Opaque,
         .color = glm::vec3{1.0F},
         .card = assets::forwardOfYaw(transform.yaw)});
  }
}

std::optional<StatusTexture> StatusBillboards::statusTexture(std::string_view image,
                                                             std::int32_t palette) {
  const auto key = std::pair{std::string{image}, palette};
  if (const auto found = statusTextures_.find(key); found != statusTextures_.end()) {
    return found->second;
  }
  std::optional<StatusTexture> texture;
  auto loaded = statusImage(*core_.files, image, palette);
  if (loaded) {
    if (auto added = core_.mapRenderer->addBillboardTexture(loaded->image)) {
      texture = StatusTexture{.texture = *added, .texelScale = loaded->texelScale};
    } else {
      loaded = std::unexpected{added.error()};
    }
  }
  if (!loaded) {
    core::logWarning("battle: no image {} (palette {}) for the status visuals: {}", image, palette,
                     loaded.error().message);
  }
  statusTextures_.emplace(key, texture);
  return texture;
}

} // namespace dwe::app
