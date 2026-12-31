#include <map/MapLayeredQuads.hpp>

#include <numeric>

namespace dwe::render {

std::span<const rhi::VertexAttribute> layeredAttributes() {
  constexpr std::size_t HalfPictures = sizeof(glm::uvec2);
  static constexpr std::array<rhi::VertexAttribute, 11> Attributes{{
      {.location = 0,
       .format = rhi::VertexFormat::Float4,
       .offset = offsetof(LayeredVertex, position)},
      {.location = 1, .format = rhi::VertexFormat::Float2, .offset = offsetof(LayeredVertex, uv)},
      {.location = 2,
       .format = rhi::VertexFormat::Float2,
       .offset = offsetof(LayeredVertex, place)},
      {.location = 3,
       .format = rhi::VertexFormat::Uint2,
       .offset = offsetof(LayeredVertex, pictures)},
      {.location = 4,
       .format = rhi::VertexFormat::Uint2,
       .offset = offsetof(LayeredVertex, pictures) + HalfPictures},
      {.location = 5, .format = rhi::VertexFormat::Float4, .offset = offsetof(LayeredVertex, part)},
      {.location = 6, .format = rhi::VertexFormat::Float2, .offset = offsetof(LayeredVertex, tint)},
      {.location = 7, .format = rhi::VertexFormat::Float2, .offset = offsetof(LayeredVertex, row)},
      {.location = 8,
       .format = rhi::VertexFormat::Float4,
       .offset = offsetof(LayeredVertex, banks)},
      {.location = 9, .format = rhi::VertexFormat::Float4, .offset = offsetof(LayeredVertex, haze)},
      {.location = 10, .format = rhi::VertexFormat::Float1, .offset = offsetof(LayeredVertex, far)},
  }};
  return Attributes;
}

float mixed(const assets::PerHour<float>& values, const assets::PerHour<float>& hours) {
  return std::inner_product(values.begin(), values.end(), hours.begin(), 0.0F);
}

void MapLayeredQuads::add(const std::array<LayeredVertex, 4>& corners) {
  const auto& [topLeft, topRight, bottomLeft, bottomRight] = corners;
  vertices_.insert(vertices_.end(),
                   {topLeft, bottomLeft, topRight, topRight, bottomLeft, bottomRight});
}

std::optional<rhi::UploadAllocation> MapLayeredQuads::upload(DrawContext& context) const {
  return context.upload().upload(std::span<const LayeredVertex>{vertices_});
}

} // namespace dwe::render
