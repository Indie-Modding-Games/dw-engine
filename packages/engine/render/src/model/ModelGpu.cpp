#include <model/ModelGpu.hpp>

#include <algorithm>
#include <span>

namespace dwe::render {

namespace {

using assets::AlphaMode;
using assets::ModelVertex;

// Alpha 0 texels are the original's transparent ones: a blended material never draws them either.
constexpr float TranslucentCutoff = 0.5F;

// The joint matrices of a model at rest: each joint's world transform in the rest pose times its
// inverse bind matrix, which is the identity only when the rest pose is the bind pose.
std::vector<glm::mat4> restJointMatrices(const assets::ModelData& model) {
  if (!model.skin) {
    return {glm::mat4{1.0F}};
  }
  std::vector<glm::mat4> world(model.nodes.size(), glm::mat4{1.0F});
  for (const std::uint32_t n : model.nodeOrder) {
    const auto& parent = model.nodes[n].parent;
    const glm::mat4 local = model.nodes[n].rest.matrix();
    world[n] = parent ? world[*parent] * local : local;
  }
  std::vector<glm::mat4> out(model.skin->joints.size());
  for (std::size_t j = 0; j < out.size(); ++j) {
    out[j] = world[model.skin->joints[j]] * model.skin->inverseBindMatrices[j];
  }
  return out;
}

struct Counts {
  std::size_t vertices = 0;
  std::size_t indices = 0;
};

Counts countsOf(const assets::ModelData& model) {
  Counts counts;
  for (const assets::ModelPrimitive& primitive : model.primitives) {
    counts.vertices += primitive.vertices.size();
    counts.indices += primitive.indices.size();
  }
  return counts;
}

GpuMaterial materialOf(const assets::ModelMaterial& material, const GpuModel& gpu,
                       const assets::ModelData& model, rhi::TextureId white) {
  const MaterialBlend blend = materialBlend(material);
  std::uint32_t flags = material.unlit ? ModelFlagUnlit : 0U;
  float cutoff = material.alphaCutoff;
  if (material.alphaMode == AlphaMode::Mask) {
    flags |= ModelFlagMask;
  } else if (blend.translucent) {
    flags |= ModelFlagMask;
    cutoff = TranslucentCutoff;
  }
  const bool hasImage = material.image && *material.image < model.images.size();
  return {.texture = material.image ? gpu.textures[*material.image] : white,
          .flags = flags,
          .alphaCutoff = cutoff,
          .baseColor = material.baseColor,
          .blend = blend,
          .doubleSided = material.doubleSided,
          .texels = hasImage ? glm::vec2{static_cast<float>(model.images[*material.image].width),
                                         static_cast<float>(model.images[*material.image].height)}
                             : glm::vec2{1.0F},
          .image = hasImage ? std::optional<std::size_t>{*material.image} : std::nullopt};
}

} // namespace

core::Result<GpuModel> uploadGeometry(Renderer& renderer, const assets::ModelData& model) {
  const Counts counts = countsOf(model);
  if (counts.vertices == 0 || counts.indices == 0) {
    return core::fail("the model has nothing to draw");
  }
  // One buffer and one upload: the vertices, then the indices (4-byte aligned, as a vertex is a
  // multiple of 4).
  static_assert(sizeof(ModelVertex) % alignof(std::uint32_t) == 0);
  const std::size_t indexOffset = counts.vertices * sizeof(ModelVertex);
  std::vector<std::byte> bytes(indexOffset + (counts.indices * sizeof(std::uint32_t)));
  std::vector<GpuPrimitive> primitives;
  primitives.reserve(model.primitives.size());
  std::size_t vertexAt = 0;
  std::size_t indexAt = 0;
  for (const assets::ModelPrimitive& primitive : model.primitives) {
    primitives.push_back({.firstIndex = static_cast<std::uint32_t>(indexAt),
                          .indexCount = static_cast<std::uint32_t>(primitive.indices.size()),
                          .vertexOffset = static_cast<std::int32_t>(vertexAt),
                          .material = primitive.material});
    std::ranges::copy(std::as_bytes(std::span{primitive.vertices}),
                      bytes.begin() + static_cast<std::ptrdiff_t>(vertexAt * sizeof(ModelVertex)));
    std::ranges::copy(std::as_bytes(std::span{primitive.indices}),
                      bytes.begin() + static_cast<std::ptrdiff_t>(
                                          indexOffset + (indexAt * sizeof(std::uint32_t))));
    vertexAt += primitive.vertices.size();
    indexAt += primitive.indices.size();
  }
  auto geometry = rhi::Buffer::createWithData(
      renderer.device(), rhi::BufferUsage::Vertex | rhi::BufferUsage::Index, bytes);
  if (!geometry) {
    return std::unexpected{geometry.error()};
  }
  return GpuModel{.geometry = std::move(*geometry),
                  .indexOffset = indexOffset,
                  .primitives = std::move(primitives),
                  .materials = {},
                  .textures = {},
                  .images = model.images,
                  .textureSizes = {},
                  .fallbackReported = false,
                  .restJoints = restJointMatrices(model),
                  .hasTranslucent = false,
                  .upscale = nullptr,
                  .staleRegions = {}};
}

void addMaterials(GpuModel& gpu, const assets::ModelData& model, rhi::TextureId white) {
  for (const assets::ModelMaterial& material : model.materials) {
    gpu.materials.push_back(materialOf(material, gpu, model, white));
    gpu.hasTranslucent = gpu.hasTranslucent || gpu.materials.back().blend.translucent;
  }
}

} // namespace dwe::render
