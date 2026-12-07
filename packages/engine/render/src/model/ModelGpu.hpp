#pragma once

#include <AssetsImage.hpp>
#include <CoreError.hpp>
#include <CoreMath.hpp>
#include <ModelData.hpp>
#include <ModelRenderer.hpp>
#include <Renderer.hpp>
#include <RhiBuffer.hpp>
#include <TextureUpscaleJob.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace dwe::render {

// skinned_model.slang's material flags.
inline constexpr std::uint32_t ModelFlagUnlit = 1;
inline constexpr std::uint32_t ModelFlagMask = 2;
// The texture is sampled smooth (TextureFilter::Smooth, Upscaled); without it, nearest.
inline constexpr std::uint32_t ModelFlagSmooth = 4;

struct GpuPrimitive {
  std::uint32_t firstIndex = 0;
  std::uint32_t indexCount = 0;
  std::int32_t vertexOffset = 0;
  std::uint32_t material = 0;
};

struct GpuMaterial {
  rhi::TextureId texture;
  std::uint32_t flags = 0;
  float alphaCutoff = 0.5F;
  glm::vec4 baseColor{1.0F};
  MaterialBlend blend;
  bool doubleSided = false;
  // The size of its image in texels (1 x 1 without one).
  glm::vec2 texels{1.0F};
  // Its image's index in GpuModel::images.
  std::optional<std::size_t> image;
};

// A region of an image updated while its upscale ran (ModelRenderer::updateImage): uploaded again
// over it.
struct StaleRegion {
  std::size_t image = 0;
  rhi::Rect region;
};

// A model uploaded for drawing.
struct GpuModel {
  // The vertices, then the indices from indexOffset.
  rhi::Buffer geometry;
  std::size_t indexOffset = 0;
  std::vector<GpuPrimitive> primitives;
  std::vector<GpuMaterial> materials;
  std::vector<rhi::TextureId> textures;
  // The textures' pixels as the model has them, to upload again for another filter.
  std::vector<assets::Image> images;
  // The size of each uploaded texture: its image's, doubled when upscaled, smaller when the GPU
  // took no larger one (ModelTextures::fallBack).
  std::vector<rhi::Extent> textureSizes;
  // Whether the log has said its textures went up smaller than asked.
  bool fallbackReported = false;
  std::vector<glm::mat4> restJoints;
  bool hasTranslucent = false;
  // Its textures being upscaled in the background (ModelRenderer::setUpscaleInBackground).
  std::unique_ptr<TextureUpscaleJob> upscale;
  std::vector<StaleRegion> staleRegions;
};

// A model's vertices and indices in one buffer and one upload, its primitives and images, and its
// joints at rest; no textures and no materials yet.
core::Result<GpuModel> uploadGeometry(Renderer& renderer, const assets::ModelData& model);

// The model's materials, on its textures (the white texture for one without an image).
void addMaterials(GpuModel& gpu, const assets::ModelData& model, rhi::TextureId white);

} // namespace dwe::render
