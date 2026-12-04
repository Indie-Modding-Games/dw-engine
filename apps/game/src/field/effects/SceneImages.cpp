#include "field/effects/SceneImages.hpp"

#include <dwe/assets/asset_id.hpp>
#include <dwe/assets/image.hpp>
#include <dwe/assets/image_palettes.hpp>
#include <dwe/assets/indexed_image.hpp>
#include <dwe/assets/map_images.hpp>
#include <dwe/assets/model_data.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/error.hpp>
#include <dwe/core/log.hpp>
#include <dwe/render/model_renderer.hpp>
#include <dwe/rhi/bindless.hpp>
#include <dwe/rhi/types.hpp>
#include <dwe/scene/components.hpp>
#include <dwe/scene/world.hpp>
#include <dwe/ui/image_reference.hpp>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "evolution/scene/EvolutionEffects.hpp"
#include "field/actors/ActorPoses.hpp"
#include "field/actors/FieldActor.hpp"
#include "field/actors/FieldCast.hpp"
#include "field/scene/FieldCore.hpp"
#include "field/scene/TextureImages.hpp"

namespace dwe::app {

namespace {

core::Result<assets::Image> stpImage(const assets::VirtualFileSystem& files, std::string_view asset,
                                     std::size_t palette) {
  auto id = assets::AssetId::parse(asset);
  if (!id) {
    return std::unexpected{id.error()};
  }
  auto png = files.read(*id);
  if (!png) {
    return std::unexpected{png.error()};
  }
  auto indexed = assets::decodeIndexedPng(*png);
  if (!indexed) {
    return std::unexpected{indexed.error()};
  }
  auto metaId = assets::AssetId::parse(std::string{asset} + std::string{assets::ImageMetaSuffix});
  if (!metaId) {
    return std::unexpected{metaId.error()};
  }
  auto meta = files.read(*metaId);
  if (!meta) {
    return std::unexpected{meta.error()};
  }
  auto palettes = assets::parseImagePalettes(
      std::string_view{reinterpret_cast<const char*>(meta->data()), meta->size()});
  if (!palettes) {
    return std::unexpected{palettes.error()};
  }
  if (palette >= palettes->size()) {
    return core::fail(std::format("{} has {} palettes", asset, palettes->size()));
  }
  // colorFromOriginal keeps the STP bit as alpha 128.
  std::vector<assets::PaletteColor> colors;
  for (const std::uint16_t color : palettes->at(palette)) {
    colors.push_back(assets::colorFromOriginal(color));
  }
  return assets::applyPalette(*indexed, colors);
}
// No image: the renderer's white texture.
constexpr std::uint32_t NoImage = 0xFFFFFFFFU;

// The corners, texels and normal of the face at `t` (a quad's two triangles), placed in the world
// by `place`.
void placeFace(BodyFace& face, const assets::ModelPrimitive& primitive, std::size_t t,
               const glm::mat4& place) {
  const auto& indices = primitive.indices;
  const glm::mat3 turn{place};
  const std::array<std::uint32_t, 4> corners{indices[t], indices[t + 2], indices[t + 1],
                                             face.count == 4 ? indices[t + 5] : indices[t]};
  glm::vec3 normal{0.0F};
  for (std::size_t i = 0; i < face.count; ++i) {
    const assets::ModelVertex& vertex = primitive.vertices.at(corners.at(i));
    face.corners.at(i) = glm::vec3{place * glm::vec4{vertex.position, 1.0F}};
    face.uvs.at(i) = vertex.uv;
    if (i < 3) {
      normal += turn * vertex.normal;
    }
  }
  face.normal = normal / 3.0F;
}

} // namespace

// The faces of one object of a model (its joint), placed in the world by `place`.
std::vector<BodyFace>
objectFaces(const assets::ModelData& model, std::uint32_t object, const glm::mat4& place,
            const std::function<rhi::TextureId(std::uint32_t)>& imageTexture) {
  std::vector<BodyFace> faces;
  std::uint32_t index = 0;
  for (const assets::ModelPrimitive& primitive : model.primitives) {
    const assets::ModelMaterial* material = primitive.material < model.materials.size()
                                                ? &model.materials[primitive.material]
                                                : nullptr;
    const std::optional<std::uint32_t> image =
        material != nullptr ? material->image : std::optional<std::uint32_t>{};
    const rhi::TextureId texture = imageTexture(image.value_or(NoImage));
    const auto& indices = primitive.indices;
    // The extracted triangle of a TMD face is (f, f + 2, f + 1), a quad's second (f + 1, f + 2,
    // f + 3): its corners f to f + 3 come back in the TMD's order
    // (packages/formats/src/model/gltf.cpp).
    for (std::size_t t = 0; t + 2 < indices.size(); t += 3) {
      const std::uint32_t first = indices[t];
      if (first >= primitive.vertices.size() || primitive.vertices[first].joints[0] != object) {
        continue;
      }
      const bool quad = t + 5 < indices.size() && indices[t + 3] == indices[t + 2] &&
                        indices[t + 4] == indices[t + 1] && indices[t + 5] == indices[t + 1] + 1;
      BodyFace face{.bone = object,
                    .index = index++,
                    .count = quad ? std::uint8_t{4} : std::uint8_t{3},
                    .texture = texture};
      placeFace(face, primitive, t, place);
      faces.push_back(face);
      if (quad) {
        t += 3;
      }
    }
  }
  return faces;
}

std::optional<rhi::TextureId> SceneImages::sceneImage(std::string_view source) {
  if (const auto found = sceneImages_.find(source); found != sceneImages_.end()) {
    return found->second;
  }
  std::optional<rhi::TextureId> texture;
  auto reference = ui::parseImageReference(source);
  auto image = reference ? ui::loadImage(*core_.files, *reference)
                         : core::Result<assets::Image>{std::unexpected{reference.error()}};
  if (image) {
    // The scenes add these images: every texel the original draws counts whole.
    setDrawnAlpha(*image, std::byte{0xFF});
    if (auto made = queueImage(*core_.renderer, *image)) {
      texture = *made;
    } else {
      core::logWarning("field: no texture for {}: {}", source, made.error().message);
    }
  } else {
    core::logWarning("field: no image {}: {}", source, image.error().message);
  }
  sceneImages_.emplace(std::string{source}, texture);
  return texture;
}

const std::vector<std::vector<BodyFace>>* SceneImages::sceneModelFaces(std::string_view asset) {
  if (const auto found = sceneModels_.find(asset); found != sceneModels_.end()) {
    return found->second ? &*found->second : nullptr;
  }
  std::optional<std::vector<std::vector<BodyFace>>> objects;
  auto id = assets::AssetId::parse(asset);
  auto model = id ? assets::loadModel(*core_.files, *id)
                  : core::Result<assets::ModelData>{std::unexpected{id.error()}};
  if (model) {
    std::vector<rhi::TextureId> textures;
    for (const assets::Image& image : model->images) {
      if (auto made = queueImage(*core_.renderer, image)) {
        textures.push_back(*made);
      } else {
        core::logWarning("field: no texture for {}: {}", asset, made.error().message);
        textures.push_back(core_.renderer->whiteTexture());
      }
    }
    const std::size_t count = model->skin ? model->skin->joints.size() : 1;
    objects.emplace();
    for (std::uint32_t object = 0; object < count; ++object) {
      objects->push_back(objectFaces(*model, object, glm::mat4{1.0F}, [&](std::uint32_t image) {
        return image < textures.size() ? textures[image] : core_.renderer->whiteTexture();
      }));
    }
  } else {
    core::logWarning("field: no model {}: {}", asset, model.error().message);
  }
  const auto placed = sceneModels_.emplace(std::string{asset}, std::move(objects)).first;
  return placed->second ? &*placed->second : nullptr;
}

std::optional<rhi::TextureId> SceneImages::stpSceneImage(std::string_view asset,
                                                         std::size_t palette) {
  const std::string key = std::format("{}#stp{}", asset, palette);
  if (const auto found = sceneImages_.find(key); found != sceneImages_.end()) {
    return found->second;
  }
  std::optional<rhi::TextureId> texture;
  if (auto image = stpImage(*core_.files, asset, palette)) {
    if (auto made = queueImage(*core_.renderer, *image)) {
      texture = *made;
    } else {
      core::logWarning("field: no texture for {}: {}", key, made.error().message);
    }
  } else {
    core::logWarning("field: no image {}: {}", key, image.error().message);
  }
  sceneImages_.emplace(key, texture);
  return texture;
}

glm::vec3 SceneImages::modelLight(glm::vec3 normal) const {
  const render::ModelLighting& lighting = core_.models->lighting();
  const float length = glm::length(normal);
  glm::vec3 light = lighting.ambient;
  if (length > 0.0F) {
    for (const render::DirectionalLight& lamp : lighting.lights) {
      const float along = glm::length(lamp.direction);
      if (along > 0.0F) {
        light += std::max(glm::dot(normal / length, -lamp.direction / along), 0.0F) * lamp.color;
      }
    }
  }
  return glm::clamp(light, glm::vec3{0.0F}, glm::vec3{2.0F});
}

std::vector<BodyFace> SceneImages::npcFaces(scene::Entity entity) {
  const auto npc = std::ranges::find(cast_.npcActors, entity, &FieldActor::entity);
  if (npc == cast_.npcActors.end() || !core_.world.alive(entity)) {
    return {};
  }
  const FieldActor& actor = **npc;
  const auto& transform = core_.world.registry().get<scene::Transform>(entity);
  const glm::mat4 world = glm::rotate(glm::translate(glm::mat4{1.0F}, transform.position),
                                      transform.yaw, glm::vec3{0.0F, 1.0F, 0.0F});
  const auto joints = actorPoses_.drawnJoints(actor);
  std::vector<BodyFace> faces;
  for (std::uint32_t bone = 0; bone < joints.size(); ++bone) {
    std::vector<BodyFace> boneFaces =
        objectFaces(*actor.model, bone, world * joints[bone], [&](std::uint32_t image) {
          return cachedModelImage(*actor.model, image, npcTexturesOf_, npcTextures_);
        });
    faces.insert(faces.end(), boneFaces.begin(), boneFaces.end());
  }
  return faces;
}

rhi::TextureId SceneImages::partnerImage(std::uint32_t image) {
  return cachedModelImage(*cast_.partnerActor->model, image, partnerTexturesOf_, partnerTextures_);
}

rhi::TextureId SceneImages::cachedModelImage(const assets::ModelData& model, std::uint32_t image,
                                             const assets::ModelData*& of,
                                             std::vector<std::optional<rhi::TextureId>>& textures) {
  if (of != &model) {
    for (const std::optional<rhi::TextureId>& texture : textures) {
      if (texture && texture->index != core_.renderer->whiteTexture().index) {
        core_.renderer->destroyTexture(*texture);
      }
    }
    textures.assign(model.images.size(), std::nullopt);
    of = &model;
  }
  if (image >= textures.size()) {
    return core_.renderer->whiteTexture();
  }
  std::optional<rhi::TextureId>& slot = textures[image];
  if (!slot) {
    const assets::Image& pixels = model.images[image];
    if (auto made = queueImage(*core_.renderer, pixels)) {
      slot = *made;
    } else {
      core::logWarning("field: no texture for a model's image {}: {}", image, made.error().message);
      slot = core_.renderer->whiteTexture();
    }
  }
  return *slot;
}

} // namespace dwe::app
