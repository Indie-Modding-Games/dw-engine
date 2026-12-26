#include <MapWaterShore.hpp>

#include <map/MapLayeredCurrent.hpp>
#include <map/MapLayeredQuads.hpp>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>

namespace dwe::render {

std::optional<LayeredBox> boxOfCurrent(const assets::Image& picture, glm::vec2 mapSize) {
  constexpr std::size_t PixelBytes = 4;
  constexpr std::size_t Blue = 2;
  glm::ivec2 first{std::numeric_limits<int>::max()};
  glm::ivec2 last{0};
  const auto width = static_cast<std::size_t>(picture.width);
  for (std::size_t texel = 0; texel < picture.pixels.size() / PixelBytes; ++texel) {
    if (picture.pixels[(texel * PixelBytes) + Blue] != std::byte{0}) {
      const glm::ivec2 at{texel % width, texel / width};
      first = glm::min(first, at);
      last = glm::max(last, at + 1);
    }
  }
  if (first.x >= last.x) {
    return std::nullopt;
  }
  const glm::vec2 pixel = mapSize / glm::vec2{picture.width, picture.height};
  return LayeredBox{.first = glm::vec2{first} * pixel, .last = glm::vec2{last} * pixel};
}

void MapLayeredCurrent::load(const assets::MapLayerImages& images,
                             const MapLayeredTextures& textures) {
  release();
  const std::string& name = images.layers.current;
  if (name.empty()) {
    return;
  }
  mapSize_ = images.mapSize;
  box_ = boxOfCurrent(*images.find(name), mapSize_);
  const auto made = [&textures](std::string_view picture) {
    return static_cast<std::uint16_t>(textures.find(picture).id.index);
  };
  every_ = {.now = {0.0F, 0.0F, 1.0F / mapSize_},
            .pictures = {glm::u16vec3{textures.ground(images.layers)}, made(name)},
            .made = {made(MapWaterShore::Noise), 0, 0, 0}};
}

std::span<const LayeredBox> MapLayeredCurrent::boxes() const {
  return box_ ? std::span{&*box_, 1} : std::span<const LayeredBox>{};
}

bool MapLayeredCurrent::draw(const LayeredView& view, const rhi::GraphicsPipeline& pipeline) {
  vertices_.clear();
  FlowVertex vertex = every_;
  vertex.now.x = static_cast<float>(view.seconds);
  std::vector<LayeredRegion> parts;
  addParts(view.regions, boxes(), parts);
  for (const LayeredRegion& part : parts) {
    addRegion(vertices_, part, [&](glm::vec2 pixel, glm::vec2 clip) {
      vertex.place = {clip, pixel / mapSize_};
      return vertex;
    });
  }
  return drawVertices(view.context, pipeline, vertices_, view.hours);
}

} // namespace dwe::render
