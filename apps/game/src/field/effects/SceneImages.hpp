#pragma once

#include <dwe/assets/model_data.hpp>
#include <dwe/rhi/bindless.hpp>
#include <dwe/scene/world.hpp>

#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "evolution/scene/EvolutionEffects.hpp"
#include "field/effects/PartnerBody.hpp"
#include "field/scene/FieldCore.hpp"

namespace dwe::app {

class ActorPoses;
struct FieldCast;
struct FieldCore;
struct SpeciesModelsState;

// The faces of one object of a model (its joint), placed in the world by `place`.
[[nodiscard]] std::vector<BodyFace>
objectFaces(const assets::ModelData& model, std::uint32_t object, const glm::mat4& place,
            const std::function<rhi::TextureId(std::uint32_t)>& imageTexture);

class SceneImages {
public:
  SceneImages(FieldCore& core, FieldCast& cast, ActorPoses& actorPoses, SpeciesModelsState& species)
      : core_(core), cast_(cast), actorPoses_(actorPoses),
        partnerBody_(core, cast, actorPoses, species, *this) {}
  // An image of the base pack ("texture/etcdat/spot256", "...?palette=1") as a texture for scene
  // primitives, every drawn texel opaque (alpha 255); loaded once. Nothing when it cannot load.
  [[nodiscard]] std::optional<rhi::TextureId> sceneImage(std::string_view source);
  // The faces of each object of a model of the base pack ("model/etcdat/tama", the death's egg),
  // in the model's own space, textured; loaded once. Nothing when it cannot load.
  [[nodiscard]] const std::vector<std::vector<BodyFace>>* sceneModelFaces(std::string_view asset);
  // The renderer's 1 x 1 white texture.
  [[nodiscard]] rhi::TextureId whiteTexture() const { return core_.renderer->whiteTexture(); }
  // One palette of an indexed image of the base pack ("texture/etcdat/etctim/002") as a texture
  // for scene primitives that keeps the original's STP bit of each colour (alpha 128, else 255;
  // 0x0000 transparent), for ScenePrim::stpMask; loaded once. Nothing when it cannot load.
  [[nodiscard]] std::optional<rhi::TextureId> stpSceneImage(std::string_view asset,
                                                            std::size_t palette);
  // How the models' lights brighten a face turned to `normal` (world space), 1 leaving its texels
  // as they are, up to 2 (the models' shading: ambient plus the three lights).
  [[nodiscard]] glm::vec3 modelLight(glm::vec3 normal) const;
  // A map NPC's faces posed as it is drawn now, every bone's, textured with its model's images;
  // none when the entity is not one of the map's NPCs.
  [[nodiscard]] std::vector<BodyFace> npcFaces(scene::Entity entity);
  // The partner's bones and faces posed as it is drawn now, for a scene's effects.
  [[nodiscard]] const EvolutionBody& partnerBody() const { return partnerBody_; }

  rhi::TextureId partnerImage(std::uint32_t image);

private:
  // A model's image from a cache of one model's textures (`of`, `textures`), made when first asked;
  // the cache drops the textures of the model it held before.
  rhi::TextureId cachedModelImage(const assets::ModelData& model, std::uint32_t image,
                                  const assets::ModelData*& of,
                                  std::vector<std::optional<rhi::TextureId>>& textures);
  FieldCore& core_;
  FieldCast& cast_;
  ActorPoses& actorPoses_;
  // The partner model whose images partnerTextures_ holds, and the textures by image.
  const assets::ModelData* partnerTexturesOf_ = nullptr;
  std::vector<std::optional<rhi::TextureId>> partnerTextures_;
  // The same for the NPC a scene draws as wireframe (npcFaces).
  const assets::ModelData* npcTexturesOf_ = nullptr;
  std::vector<std::optional<rhi::TextureId>> npcTextures_;
  std::map<std::string, std::optional<rhi::TextureId>, std::less<>> sceneImages_;
  std::map<std::string, std::optional<std::vector<std::vector<BodyFace>>>, std::less<>>
      sceneModels_;
  PartnerBody partnerBody_;
};

} // namespace dwe::app
