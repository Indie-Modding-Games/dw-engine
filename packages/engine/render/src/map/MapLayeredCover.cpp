#include <map/MapLayeredCover.hpp>
#include <map/MapQuads.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace dwe::render {

namespace {

// Under the least a pixel covers nothing; from HidingCover on it hides what is drawn later.
constexpr float LeastCover = 0.01F;
constexpr float HidingCover = 0.5F;
constexpr float WholeCover = 2.0F;

bool holdsSomething(const assets::Image& cover, glm::uvec2 first, glm::uvec2 last) {
  for (std::uint32_t y = first.y; y < last.y; ++y) {
    for (std::uint32_t x = first.x; x < last.x; ++x) {
      if (cover.pixels[(((std::size_t{y} * cover.width) + x) * 4) + 3] != std::byte{0}) {
        return true;
      }
    }
  }
  return false;
}

} // namespace

std::vector<PixelRect> coverRects(const assets::Image& cover, glm::vec2 mapSize) {
  std::vector<PixelRect> rects;
  const float scale = static_cast<float>(cover.width) / mapSize.x;
  const auto cell = static_cast<std::uint32_t>(CoverCell * scale);
  const glm::uvec2 size{cover.width, cover.height};
  // A texel more on each side: the filter reads the neighbours.
  const auto covered = [&](std::uint32_t x, std::uint32_t y) {
    const glm::uvec2 first{x == 0 ? 0 : x - 1, y == 0 ? 0 : y - 1};
    return holdsSomething(cover, first, glm::min(glm::uvec2{x, y} + cell + 1U, size));
  };
  for (std::uint32_t y = 0; y < size.y; y += cell) {
    bool open = false;
    for (std::uint32_t x = 0; x < size.x; x += cell) {
      if (!covered(x, y)) {
        open = false;
        continue;
      }
      if (!open) {
        rects.push_back({.origin = glm::vec2{x, y} / scale, .size = {0.0F, CoverCell}});
        open = true;
      }
      rects.back().size.x += CoverCell;
    }
  }
  return rects;
}

void MapLayeredCover::load(const assets::MapCover& cover, const assets::Image& image,
                           LayeredTexture texture, glm::vec2 mapSize) {
  cover_ = cover;
  texture_ = texture;
  mapSize_ = mapSize;
  rects_ = coverRects(image, mapSize);
}

void MapLayeredCover::draw(DrawContext& context, const MapCamera& camera,
                           const MapHdSampling& ground, const MapLayeredPipelines& pipelines,
                           float shade, const LayeredPush& hours,
                           const std::optional<HazeShown>& haze) {
  const glm::vec2 seenFrom = camera.scroll();
  const glm::vec2 seenTo = seenFrom + camera.visibleSize();
  quads_.clear();
  for (const PixelRect& rect : rects_) {
    const glm::vec2 end = rect.origin + rect.size;
    if (end.x <= seenFrom.x || end.y <= seenFrom.y || rect.origin.x >= seenTo.x ||
        rect.origin.y >= seenTo.y) {
      continue;
    }
    // The shader gives each pixel its own depth.
    const auto corners = backgroundCorners(camera, rect.origin, end, MapNearClip);
    const auto vertex = [&](std::size_t corner, glm::vec2 pixel) {
      return LayeredVertex{.position = corners[corner],
                           .uv = pixel / mapSize_,
                           .tint = {shade, 1.0F},
                           .banks = haze ? haze->banks(pixel) : glm::vec4{0.0F},
                           .far = haze ? haze->far(pixel.y) : 0.0F};
    };
    quads_.add({vertex(0, rect.origin), vertex(1, {end.x, rect.origin.y}),
                vertex(2, {rect.origin.x, end.y}), vertex(3, end)});
  }
  drawn_ = quads_.empty() || !ground.screen ? std::nullopt : quads_.upload(context);
  if (!drawn_) {
    return;
  }
  push_ = {.cover = texture_.id.index,
           .near = cover_.near,
           .far = cover_.far,
           .screen = ground.screenTexture,
           .screenShiftX = ground.screenShift.x,
           .screenShiftY = ground.screenShift.y,
           .from = LeastCover,
           .to = WholeCover,
           .hazeNoise = hours.hazeNoise,
           .hazeGround = hours.hazeGround};
  if (haze) {
    push_.haze = {haze->colour.r, haze->colour.g, haze->colour.b, haze->colour.a};
  }
  rhi::CommandList& commands = context.commands();
  commands.bindVertexBuffer(*drawn_);
  commands.bindPipeline(pipelines.cover);
  commands.pushConstants(push_);
  commands.draw(quads_.size());
}

void MapLayeredCover::hide(DrawContext& context, const MapLayeredPipelines& pipelines) {
  if (!drawn_) {
    return;
  }
  push_.from = HidingCover;
  push_.opacity = 0.0F;
  push_.haze = {};
  rhi::CommandList& commands = context.commands();
  commands.bindVertexBuffer(*drawn_);
  commands.bindPipeline(pipelines.coverDepth);
  commands.pushConstants(push_);
  commands.draw(quads_.size());
}

} // namespace dwe::render
