#include "FishingWaterPrims.hpp"

#include <FishingTable.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "field/scene/FieldParts.hpp"
#include "fishing_look.hpp"
#include "scene_prims.hpp"

namespace dwe::app {
namespace {

// The map's fishing image (ETCDAT/FISHING.TIM, FISHING2.TIM): 256 x 116 texels.
constexpr glm::vec2 FishingImageSize{256.0F, 116.0F};
// FISH_drawBaitSprite: the item's icon of ETCDAT/ITEM.TIM (16 x 16 cells in rows of 16, 15 texels
// drawn), a square facing the screen of the map's splash size to each side of the bait.
constexpr std::string_view ItemImage = "texture/etcdat/item";
constexpr glm::vec2 ItemImageSize{256.0F, 128.0F};
constexpr std::int32_t IconSide = 16;
constexpr std::int32_t IconsPerRow = 16;
constexpr float IconTexels = 15.0F;
// FISH_loadSeadramonModel: ETCDAT/SEA.TMD, five objects, one a piece of the body.
constexpr std::string_view SeaSerpentModel = "model/etcdat/sea";

using Prims = std::vector<ScenePrim>;

// A quad of the fishing image's rectangle, corners in POLY_FT4 order (top left, top right, bottom
// left, bottom right).
ScenePrim spriteQuad(const game::fishing::FishSprite& sprite, rhi::TextureId texture) {
  const glm::vec2 from = glm::vec2{sprite.texel} / FishingImageSize;
  const glm::vec2 to = glm::vec2{sprite.texel + sprite.size} / FishingImageSize;
  ScenePrim prim{.shape = ScenePrim::Shape::Quad, .texture = texture};
  prim.corners[0].uv = from;
  prim.corners[1].uv = {to.x, from.y};
  prim.corners[2].uv = {from.x, to.y};
  prim.corners[3].uv = to;
  return prim;
}

// FISH_drawFishingLine: from the rod's tip to the bobber, cut to the visible window, in the
// tension's colour.
void addLine(Prims& prims, FieldFeature& scene, const game::fishing::Fishing& water,
             const render::MapCamera& camera) {
  if (!water.tackle().lineShown) {
    return;
  }
  const std::optional<render::BackgroundPoint> from =
      camera.projectToBackground(water.tackle().lineStart);
  const std::optional<render::BackgroundPoint> to =
      camera.projectToBackground(water.tackle().bobber.position);
  if (!from || !to) {
    return;
  }
  const glm::vec2 min = camera.scroll();
  const glm::vec2 max = min + camera.visibleSize();
  const glm::vec4 color{glm::vec3{water.tension().color} / 255.0F, 1.0F};
  for (const auto& piece :
       game::fishing::fishingLine({.pixel = from->pixel, .depth = from->viewDepth},
                                  {.pixel = to->pixel, .depth = to->viewDepth}, min, max)) {
    ScenePrim line{.shape = ScenePrim::Shape::Line,
                   .color = color,
                   .texture = scene.parts().overlays.sceneImages.whiteTexture()};
    for (std::size_t end = 0; end < piece.size(); ++end) {
      line.corners.at(end).clip = camera.backgroundToClip(piece.at(end).pixel, piece.at(end).depth);
    }
    prims.push_back(line);
  }
}

ScenePrim serpentFace(const BodyFace& face, const glm::mat4& place, rhi::TextureId white,
                      const ScenePrimFrame& frame) {
  ScenePrim prim{.shape = face.count == 4 ? ScenePrim::Shape::Quad : ScenePrim::Shape::Triangle,
                 .texture = white,
                 .blend = ScenePrimBlend::Subtractive};
  for (std::size_t corner = 0; corner < face.count; ++corner) {
    prim.corners.at(corner).clip =
        frame.clip(glm::vec3{place * glm::vec4{face.corners.at(corner), 1.0F}});
  }
  return prim;
}

// FISH_drawSeadramon: the sea serpent's five pieces, each turned as the head was a frame later
// than the one before, drawn subtractive. Its faces read an 8 x 8 corner of the texture page that
// is empty in the model's own image (the original finds it filled in its video memory); the
// shape measured on the water is black, the most a subtraction takes: white is subtracted.
void addSerpent(Prims& prims, FieldFeature& scene, const game::fishing::Fish& fish,
                const std::vector<std::vector<BodyFace>>* pieces, const ScenePrimFrame& frame) {
  if (fish.kind != game::fishing::SeaSerpentKind || pieces == nullptr) {
    return;
  }
  const auto body = game::fishing::seaSerpentBody(fish.position, fish.turns);
  for (std::size_t index = 0; index < body.size() && index < pieces->size(); ++index) {
    const glm::mat4 place = glm::rotate(glm::translate(glm::mat4{1.0F}, body.at(index).position),
                                        body.at(index).yaw, glm::vec3{0.0F, 1.0F, 0.0F});
    for (const BodyFace& face : pieces->at(index)) {
      prims.push_back(
          serpentFace(face, place, scene.parts().overlays.sceneImages.whiteTexture(), frame));
    }
  }
}

// FISH_drawRipple: a card standing on the water along x, semi-transparent adding (flags 5),
// sorted a little nearer than its depth.
void addRipples(Prims& prims, FieldFeature& scene, const game::fishing::Fishing& water,
                const assets::FishingMapEntry& map, const ScenePrimFrame& frame) {
  const std::optional<rhi::TextureId> rings =
      scene.parts().overlays.sceneImages.stpSceneImage(map.image, 0);
  if (!rings) {
    return;
  }
  for (const auto& slot : water.pond().ripples.slots()) {
    const std::optional<game::fishing::FishSprite> sprite =
        slot ? game::fishing::rippleSprite(*slot) : std::nullopt;
    if (!sprite) {
      continue;
    }
    const float unit = game::fishing::rippleUnitsPerTexel(map.scale, slot->scale);
    ScenePrim prim = spriteQuad(*sprite, *rings);
    prim.blend = ScenePrimBlend::Additive;
    prim.stpMask = true;
    const glm::vec2 left = glm::vec2{-sprite->origin} * unit;
    const glm::vec2 right = glm::vec2{sprite->size - sprite->origin} * unit;
    for (std::size_t corner = 0; corner < 4; ++corner) {
      // The original's y points down.
      const glm::vec3 offset{(corner % 2) == 0 ? left.x : right.x, 0.0F, 0.0F};
      const float down = corner < 2 ? left.y : right.y;
      prim.corners.at(corner).clip = frame.clipNearer(
          slot->position + offset - glm::vec3{0.0F, down, 0.0F}, game::fishing::RippleNearer);
    }
    prims.push_back(prim);
  }
}

// FISH_drawMarker: the heart or the cross at the fish's point on the screen, in screen pixels,
// in front of everything (ordering table 0x42).
void addMarkers(Prims& prims, FieldFeature& scene, const game::fishing::Fishing& water,
                const assets::FishingMapEntry& map, const ScenePrimFrame& frame) {
  const std::optional<rhi::TextureId> marks =
      scene.parts().overlays.sceneImages.sceneImage(std::format("{}?palette={}", map.image, 4));
  if (!marks) {
    return;
  }
  for (const auto& slot : water.pond().markers.slots()) {
    if (!slot || frame.depth(slot->position) <= 0.0F) {
      continue;
    }
    const game::fishing::FishSprite sprite = game::fishing::markerSprite(*slot);
    ScenePrim prim = spriteQuad(sprite, *marks);
    const glm::vec4 at = clipInFront(frame.clip(slot->position));
    const glm::vec2 left = -glm::vec2{sprite.origin};
    const glm::vec2 right = glm::vec2{sprite.size - sprite.origin};
    for (std::size_t corner = 0; corner < 4; ++corner) {
      prim.corners.at(corner).clip = at;
      prim.corners.at(corner).offset = {(corner % 2) == 0 ? left.x : right.x,
                                        corner < 2 ? left.y : right.y};
    }
    prims.push_back(prim);
  }
}

// FISH_drawBaitSprite: the bait, or the catch on its way to the hand, as its item's icon while it
// is above the water.
void addBait(Prims& prims, FieldFeature& scene, const assets::ItemEntry& item, glm::vec3 position,
             float half, const ScenePrimFrame& frame) {
  if (!item.iconPalette || position.y <= 0.0F || frame.depth(position) <= 0.0F) {
    return;
  }
  const std::optional<rhi::TextureId> icons = scene.parts().overlays.sceneImages.sceneImage(
      std::format("{}?palette={}", ItemImage, *item.iconPalette));
  if (!icons) {
    return;
  }
  const glm::vec2 texel{static_cast<float>((item.index % IconsPerRow) * IconSide),
                        static_cast<float>((item.index / IconsPerRow) * IconSide)};
  const glm::vec2 from = texel / ItemImageSize;
  const glm::vec2 to = (texel + glm::vec2{IconTexels}) / ItemImageSize;
  // A square parallel to the screen: the camera's right and up in the world.
  const glm::vec3 right{frame.view[0][0], frame.view[1][0], frame.view[2][0]};
  const glm::vec3 up{frame.view[0][1], frame.view[1][1], frame.view[2][1]};
  ScenePrim prim{.shape = ScenePrim::Shape::Quad, .texture = *icons};
  const std::array<glm::vec2, 4> uvs{from, glm::vec2{to.x, from.y}, glm::vec2{from.x, to.y}, to};
  for (std::size_t corner = 0; corner < 4; ++corner) {
    const float x = (corner % 2) == 0 ? -half : half;
    const float y = corner < 2 ? half : -half;
    prim.corners.at(corner).clip = frame.clip(position + (right * x) + (up * y));
    prim.corners.at(corner).uv = uvs.at(corner);
  }
  prims.push_back(prim);
}

void addMapSprites(Prims& prims, FieldFeature& scene, const session::FishingAdapter& fishing,
                   const assets::ItemTable& items, const ScenePrimFrame& frame) {
  const game::fishing::Fishing& water = *fishing.fishing();
  const assets::FishingMapEntry* map = fishing.map();
  if (map != nullptr && !map->image.empty()) {
    addRipples(prims, scene, water, *map, frame);
    addMarkers(prims, scene, water, *map, frame);
  }
  addFishingRod(scene, water, frame, prims);
  const std::optional<assets::ItemHandle> item = fishing.tackle().itemOfNumber(water.baitItem());
  if (const std::optional<glm::vec3> bait = water.tackle().bait(); map != nullptr && bait && item) {
    addBait(prims, scene, items.at(*item), *bait, static_cast<float>(map->splash), frame);
  }
}

} // namespace

void showFishingCamera(FieldFeature& scene, const game::fishing::Fishing& water) {
  const render::MapCamera* camera = scene.parts().view.camera.camera();
  const std::optional<glm::ivec2>& centre = water.cameraCentre();
  if (camera == nullptr || !centre) {
    scene.parts().view.camera.setCameraPixel(std::nullopt);
    return;
  }
  scene.parts().view.camera.setCameraPixel(glm::vec2{*centre} +
                                           (camera->desc().backgroundSize * 0.5F));
}

void showFishingWater(FieldFeature& scene, const session::FishingAdapter& fishing,
                      const assets::ItemTable& items) {
  const game::fishing::Fishing& water = *fishing.fishing();
  const render::MapCamera* camera = scene.parts().view.camera.camera();
  Prims prims;
  if (camera == nullptr || water.disabled()) {
    scene.parts().overlays.storyOverlay.setMinigamePrims(std::move(prims));
    return;
  }
  addLine(prims, scene, water, *camera);
  const ScenePrimFrame frame{
      .view = camera->view(), .projection = camera->projection(), .pixelScale = camera->scale()};
  const std::vector<std::vector<BodyFace>>* pieces =
      scene.parts().overlays.sceneImages.sceneModelFaces(SeaSerpentModel);
  for (const game::fishing::Fish& fish : water.pond().fish) {
    addSerpent(prims, scene, fish, pieces, frame);
  }
  if (water.hooked()) {
    addSerpent(prims, scene, *water.hooked(), pieces, frame);
  }
  addFishingFish(scene, water, frame, prims);
  addMapSprites(prims, scene, fishing, items, frame);
  scene.parts().overlays.storyOverlay.setMinigamePrims(std::move(prims));
}

} // namespace dwe::app
