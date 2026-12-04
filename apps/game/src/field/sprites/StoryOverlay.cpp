#include "field/sprites/StoryOverlay.hpp"

#include <dwe/render/map_camera.hpp>
#include <dwe/rhi/bindless.hpp>

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include <cstddef>
#include <optional>
#include <vector>

#include "field/effects/SceneImages.hpp"
#include "field/scene/CameraFrame.hpp"
#include "field/scene/FieldCore.hpp"
#include "scene_prims.hpp"

namespace dwe::app {

void StoryOverlay::addStorySprites(std::vector<ScenePrim>& prims) {
  const ScenePrimFrame frame = cameraFrame(core_.mapRenderer->camera());
  for (const StorySprite& sprite : state_.storySprites) {
    const std::optional<rhi::TextureId> texture =
        sceneImages_.stpSceneImage(sprite.image, sprite.palette);
    if (!texture || frame.depth(sprite.point) <= 0.0F) {
      continue;
    }
    // GsSortSprite: the sprite's centre (mx, my) on the point, scaled about it.
    const glm::vec4 clip = frame.clip(sprite.point);
    const glm::vec2 half = sprite.side * (sprite.scale / 2.0F);
    const glm::vec2 from = sprite.texel / sprite.imageSize;
    const glm::vec2 to = (sprite.texel + sprite.side) / sprite.imageSize;
    ScenePrim prim{.shape = ScenePrim::Shape::Quad,
                   .texture = *texture,
                   .blend = ScenePrimBlend::Additive,
                   .stpMask = true};
    prim.corners[0] = {.clip = clip, .offset = {-half.x, -half.y - sprite.lift}, .uv = from};
    prim.corners[1] = {
        .clip = clip, .offset = {half.x, -half.y - sprite.lift}, .uv = {to.x, from.y}};
    prim.corners[2] = {
        .clip = clip, .offset = {-half.x, half.y - sprite.lift}, .uv = {from.x, to.y}};
    prim.corners[3] = {.clip = clip, .offset = {half.x, half.y - sprite.lift}, .uv = to};
    prims.push_back(prim);
  }
}

void StoryOverlay::addPointQuads(std::vector<ScenePrim>& prims) {
  const ScenePrimFrame frame = cameraFrame(core_.mapRenderer->camera());
  for (const PointQuad& quad : state_.pointQuads) {
    const std::optional<rhi::TextureId> texture =
        sceneImages_.stpSceneImage(quad.image, quad.palette);
    if (!texture || frame.depth(quad.point) <= 0.0F) {
      continue;
    }
    const glm::vec4 clip = frame.clip(quad.point);
    ScenePrim prim{.shape = ScenePrim::Shape::Quad, .color = quad.color, .texture = *texture};
    for (std::size_t corner = 0; corner < prim.corners.size(); ++corner) {
      prim.corners.at(corner) = {.clip = clip,
                                 .offset = quad.offsets.at(corner),
                                 .uv = quad.texels.at(corner) / quad.imageSize};
    }
    prims.push_back(prim);
  }
}

} // namespace dwe::app
