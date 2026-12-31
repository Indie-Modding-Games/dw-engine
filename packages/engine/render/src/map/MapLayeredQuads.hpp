#pragma once

#include <CoreMath.hpp>
#include <MapLayers.hpp>
#include <RenderDrawer.hpp>
#include <RhiPipeline.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace dwe::render {

// A rectangle of what is drawn into, in clip space, and the background pixels seen there.
struct LayeredRegion {
  glm::vec2 clipMin{0.0F};
  glm::vec2 clipMax{0.0F};
  glm::vec2 pixelMin{0.0F};
  glm::vec2 pixelMax{0.0F};
};

// One vertex of map_layers.slang and map_cover.slang.
struct LayeredVertex {
  glm::vec4 position{0.0F};
  glm::vec2 uv{0.0F};
  // Where on the map, 0 to 1, its light is read.
  glm::vec2 place{0.0F};
  // The picture of each hour, and LayerFlags.
  glm::uvec4 pictures{0};
  // The part of the picture that may be read: first and last uv.
  glm::vec4 part{0.0F, 0.0F, 1.0F, 1.0F};
  // The shade, and the opacity.
  glm::vec2 tint{1.0F};
  // How wide a row is of the nearest one, and how far across the picture it has gone.
  glm::vec2 row{1.0F, 0.0F};
  // The haze (HazeShown): where its banks are, its colour and how much there is, and how far this
  // is.
  glm::vec4 banks{0.0F};
  glm::vec4 haze{0.0F};
  float far = 0.0F;
};

// The flags of map_layers.slang.
enum LayerFlags : std::uint32_t {
  LayerRepeats = 1,
  LayerSolid = 2,
  LayerLit = 4,
  LayerClears = 8,
  LayerPoint = 16,
  LayerCloud = 32,
  LayerGlow = 64,
  LayerForeign = 128,
  LayerInsect = 256,
  LayerHaze = 512,
};

std::span<const rhi::VertexAttribute> layeredAttributes();

// A value of each hour, at the mix of hours that is shown.
[[nodiscard]] float mixed(const assets::PerHour<float>& values,
                          const assets::PerHour<float>& hours);

// Uploads and draws the vertices; false when there is no room for them this frame.
template <typename Vertex, typename Push>
[[nodiscard]] bool drawVertices(DrawContext& context, const rhi::GraphicsPipeline& pipeline,
                                const std::vector<Vertex>& vertices, const Push& push) {
  if (vertices.empty()) {
    return true;
  }
  const auto uploaded = context.upload().upload(std::span<const Vertex>{vertices});
  if (!uploaded) {
    return false;
  }
  rhi::CommandList& commands = context.commands();
  commands.bindVertexBuffer(*uploaded);
  commands.bindPipeline(pipeline);
  commands.pushConstants(push);
  commands.draw(static_cast<std::uint32_t>(vertices.size()));
  return true;
}

// The vertices of one draw of the layers, kept between frames to draw without allocating.
class MapLayeredQuads {
public:
  void clear() { vertices_.clear(); }
  [[nodiscard]] bool empty() const { return vertices_.empty(); }
  [[nodiscard]] std::uint32_t size() const { return static_cast<std::uint32_t>(vertices_.size()); }
  static constexpr std::uint32_t QuadVertices = 6;
  // Adds two triangles: the corners top-left, top-right, bottom-left and bottom-right.
  void add(const std::array<LayeredVertex, 4>& corners);
  // Adds a rectangle of the target; `vertexAt` gives the rest of the corner at a background pixel.
  template <typename VertexAt>
  void add(const LayeredRegion& region, VertexAt&& vertexAt) {
    const auto corner = [&](glm::vec2 at) {
      LayeredVertex vertex = vertexAt(glm::mix(region.pixelMin, region.pixelMax, at));
      vertex.position = {glm::mix(region.clipMin, region.clipMax, at), 0.0F, 1.0F};
      return vertex;
    };
    add({corner({0.0F, 0.0F}), corner({1.0F, 0.0F}), corner({0.0F, 1.0F}), corner({1.0F, 1.0F})});
  }
  // Copies the vertices to this frame's upload memory; nothing when there is no room.
  [[nodiscard]] std::optional<rhi::UploadAllocation> upload(DrawContext& context) const;
  // Uploads and draws them all; nothing when there are none, or no room.
  template <typename Push>
  void draw(DrawContext& context, const rhi::GraphicsPipeline& pipeline, const Push& push) const {
    static_cast<void>(drawVertices(context, pipeline, vertices_, push));
  }

private:
  std::vector<LayeredVertex> vertices_;
};

} // namespace dwe::render
