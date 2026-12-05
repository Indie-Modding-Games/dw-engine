#include <ModelGltf.hpp>

#include <algorithm>
#include <cstdint>
#include <format>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <tuple>
#include <utility>

#include "GltfAnimation.hpp"
#include "GltfDocument.hpp"
#include "GltfMath.hpp"
#include "GltfMesh.hpp"

namespace dwe::formats::model {

namespace {

using gltf::Document;
using gltf::ImagePart;
using gltf::MaterialGroups;
using gltf::MaterialKey;
using gltf::Rigid;

using ImageKey = std::tuple<int, int, ImagePart>; // texture, palette, part
using ImageIndices = std::map<ImageKey, std::size_t>;

BonePose identityPose() {
  return {.scale = {4096, 4096, 4096}, .rotation = {}, .location = {}};
}

core::Result<void> checkInputs(const Tmd& tmd, std::span<const SkeletonBone> skeleton,
                               std::span<const Animation> animations,
                               std::span<const ModelTexture> textures) {
  if (auto valid = validateSkeleton(skeleton, tmd.objects.size()); !valid) {
    return std::unexpected(valid.error());
  }
  for (const Animation& animation : animations) {
    if (animation.boneCount != skeleton.size()) {
      return core::fail(std::format("animation {} has {} bones but the skeleton has {}",
                                    animation.id, animation.boneCount, skeleton.size()));
    }
  }
  if (skeleton.size() > MaxAnimationBones) {
    return core::fail(std::format("a skeleton of {} bones is not supported", skeleton.size()));
  }
  if (std::ranges::any_of(textures, [](const ModelTexture& texture) {
        return texture.width == 0 || texture.height == 0;
      })) {
    return core::fail("a texture has no size");
  }
  return {};
}

// The default pose is the first animation's first tick, as the original shows a model before it
// animates. The bind pose is the same without scale, so it can always be inverted.
std::vector<BonePose> defaultPoses(std::size_t boneCount, std::span<const Animation> animations) {
  std::vector<BonePose> defaults(boneCount, identityPose());
  if (!animations.empty()) {
    for (std::size_t bone = 1; bone < boneCount; ++bone) {
      defaults[bone] = animations.front().pose(0, bone);
    }
  }
  return defaults;
}

// Adds a node per bone and the inverse bind matrices; returns each bone's bind pose.
std::vector<Rigid> addSkeleton(Document& document, std::span<const SkeletonBone> skeleton,
                               std::span<const BonePose> defaults) {
  std::vector<Rigid> bind(skeleton.size());
  std::vector<float> inverseBind;
  for (std::size_t bone = 0; bone < skeleton.size(); ++bone) {
    const BonePose& pose = defaults[bone];
    const Rigid local{.rotation = gltf::toGltfRotation(pose.rotation),
                      .translation = gltf::toGltf(pose.location)};
    const std::int8_t parent = skeleton[bone].parentIndex;
    bind[bone] = parent < 0 ? local : bind[static_cast<std::size_t>(parent)].then(local);
    const auto matrix = bind[bone].inverseMatrix();
    inverseBind.insert(inverseBind.end(), matrix.begin(), matrix.end());

    document.nodes.push_back({.name = std::format("bone_{:02}", bone),
                              .children = {},
                              .translation = local.translation,
                              .rotation = local.rotation,
                              .scale = gltf::toGltfScale(pose.scale)});
    if (parent >= 0) {
      document.nodes[static_cast<std::size_t>(parent)].children.push_back(bone);
    }
  }
  document.inverseBindMatrices =
      document.addAccessor(inverseBind, cgltf_component_type_r_32f, cgltf_type_mat4, false);
  return bind;
}

core::Result<MaterialGroups> groupPrimitives(const Tmd& tmd, std::span<const SkeletonBone> skeleton,
                                             std::span<const Rigid> bind,
                                             std::span<const ModelTexture> textures) {
  MaterialGroups groups;
  for (std::size_t bone = 0; bone < skeleton.size(); ++bone) {
    if (skeleton[bone].objIndex < 0) {
      continue;
    }
    const gltf::PlacedObject placed{
        .object = tmd.objects[static_cast<std::size_t>(skeleton[bone].objIndex)],
        .bind = bind[bone],
        .bone = bone};
    for (const TmdPrimitive& primitive : placed.object.primitives) {
      if (auto added = gltf::addPrimitive(placed, primitive, textures, groups); !added) {
        return std::unexpected(added.error());
      }
    }
  }
  return groups;
}

// One image per texture, palette and part in use, in that order. Palettes are only set when a
// texture has them.
ImageIndices addImages(Document& document, const MaterialGroups& groups,
                       std::span<const ModelTexture> textures) {
  ImageIndices imageOf;
  for (const auto& [key, group] : groups) {
    if (key.palette >= 0) {
      imageOf.emplace(ImageKey{key.texture, key.palette, key.part}, 0);
    }
  }
  for (auto& [where, image] : imageOf) {
    const auto& [texture, palette, part] = where;
    image = document.imageViews.size();
    const TexturePalette& drawn =
        textures[static_cast<std::size_t>(texture)].palettes[static_cast<std::size_t>(palette)];
    const std::span<const std::byte> png = part == ImagePart::Plain ? drawn.plainPng
                                           : part == ImagePart::Stp ? drawn.stpPng
                                                                    : drawn.png;
    document.imageViews.push_back(document.addView(png));
  }
  return imageOf;
}

// Where a material's texels and palette sit in VRAM, so the original's addressing can be traced
// back.
std::string materialExtras(const MaterialKey& key, std::span<const ModelTexture> textures) {
  if (key.texture < 0) {
    return std::format(R"({{"blending":{}}})", key.blending);
  }
  const ModelTexture& texture = textures[static_cast<std::size_t>(key.texture)];
  std::string clut = "null";
  if (key.palette >= 0) {
    const TexturePalette& palette = texture.palettes[static_cast<std::size_t>(key.palette)];
    clut = std::format("[{},{}]", palette.clutX, palette.clutY);
  }
  return std::format(R"({{"image":[{},{}],"depth":{},"clut":{},"blending":{}}})", texture.pixelX,
                     texture.pixelY, texture.depth, clut, key.blending);
}

// The attributes of one primitive, added as accessors of the document.
struct AttributeSink {
  Document& document;
  gltf::PrimitiveInfo& primitive;

  template <typename T>
  void add(const char* name, cgltf_attribute_type type, const std::vector<T>& values,
           cgltf_component_type component, cgltf_type shape, bool withBounds = false) const {
    primitive.attributes.push_back(
        {.name = name,
         .type = type,
         .accessor = document.addAccessor(values, component, shape, withBounds)});
  }
};

gltf::PrimitiveInfo addGroup(Document& document, const gltf::Group& group) {
  gltf::PrimitiveInfo primitive{
      .attributes = {}, .indices = 0, .material = document.materials.size() - 1};
  const AttributeSink sink{.document = document, .primitive = primitive};
  constexpr auto Floats = cgltf_component_type_r_32f;
  sink.add("POSITION", cgltf_attribute_type_position, group.positions, Floats, cgltf_type_vec3,
           true);
  if (!group.normals.empty()) {
    sink.add("NORMAL", cgltf_attribute_type_normal, group.normals, Floats, cgltf_type_vec3);
  }
  if (!group.uvs.empty()) {
    sink.add("TEXCOORD_0", cgltf_attribute_type_texcoord, group.uvs, Floats, cgltf_type_vec2);
  }
  if (!group.colors.empty()) {
    sink.add("COLOR_0", cgltf_attribute_type_color, group.colors, Floats, cgltf_type_vec3);
  }
  sink.add("JOINTS_0", cgltf_attribute_type_joints, group.joints, cgltf_component_type_r_8u,
           cgltf_type_vec4);
  sink.add("WEIGHTS_0", cgltf_attribute_type_weights, group.weights, Floats, cgltf_type_vec4);
  primitive.indices = document.addIndices(group.indices, group.vertexCount);
  return primitive;
}

void addMaterials(Document& document, const MaterialGroups& groups,
                  std::span<const ModelTexture> textures) {
  const ImageIndices imageOf = addImages(document, groups, textures);
  for (const auto& [key, group] : groups) {
    std::optional<std::size_t> image;
    if (key.palette >= 0) {
      image = imageOf.find(ImageKey{key.texture, key.palette, key.part})->second;
    }
    document.materials.push_back(key);
    document.materialImages.push_back(image);
    document.materialExtras.push_back(materialExtras(key, textures));
    document.primitives.push_back(addGroup(document, group));
  }
}

} // namespace

std::string animationName(std::size_t id) {
  return std::format("anim_{:02}", id);
}

core::Result<std::vector<std::byte>> writeModelGlb(const Tmd& tmd,
                                                   std::span<const SkeletonBone> skeleton,
                                                   std::span<const Animation> animations,
                                                   std::span<const ModelTexture> textures) {
  if (auto valid = checkInputs(tmd, skeleton, animations, textures); !valid) {
    return std::unexpected(valid.error());
  }
  const std::vector<BonePose> defaults = defaultPoses(skeleton.size(), animations);
  Document document;
  const std::vector<Rigid> bind = addSkeleton(document, skeleton, defaults);
  auto groups = groupPrimitives(tmd, skeleton, bind, textures);
  if (!groups) {
    return std::unexpected(groups.error());
  }
  addMaterials(document, *groups, textures);
  for (const Animation& animation : animations) {
    gltf::addAnimation(document, animation, defaults);
  }
  return gltf::writeGlb(document, skeleton.size());
}

} // namespace dwe::formats::model
