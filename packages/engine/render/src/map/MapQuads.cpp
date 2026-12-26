#include <CoreLog.hpp>

#include <map/MapQuads.hpp>

namespace dwe::render {

using assets::SpriteBlend;

std::array<glm::vec4, 4> backgroundCorners(const MapCamera& camera, glm::vec2 min, glm::vec2 max,
                                           float depth) {
  return {camera.backgroundToClip(min, depth), camera.backgroundToClip({max.x, min.y}, depth),
          camera.backgroundToClip({min.x, max.y}, depth), camera.backgroundToClip(max, depth)};
}

float blendAlpha(SpriteBlend blend) {
  switch (blend) {
  case SpriteBlend::Average:
    return 0.5F;
  case SpriteBlend::AddQuarter:
    return 0.25F;
  default:
    return 1.0F;
  }
}

void MapQuads::clear() {
  vertices_.clear();
  runs_.clear();
}

void MapQuads::add(const MapQuad& quad) {
  const QuadSampling& sampling = quad.sampling;
  const glm::uvec2 mode{static_cast<std::uint32_t>(sampling.mode), sampling.source};
  // `right` and `bottom` pick each corner's coordinates from the minimum or the maximum.
  const auto vertex = [&](std::size_t corner, bool right, bool bottom) {
    const auto pick = [right, bottom](glm::vec2 min, glm::vec2 max) {
      return glm::vec2{right ? max.x : min.x, bottom ? max.y : min.y};
    };
    return MapVertex{.position = quad.corners[corner],
                     .uv = pick(quad.uvMin, quad.uvMax),
                     .textures = quad.textures,
                     .color = quad.color,
                     .sampling = mode,
                     .sourceUv = pick(sampling.sourceMin, sampling.sourceMax),
                     .rect = sampling.rect};
  };
  const MapVertex topLeft = vertex(0, false, false);
  const MapVertex topRight = vertex(1, true, false);
  const MapVertex bottomLeft = vertex(2, false, true);
  const MapVertex bottomRight = vertex(3, true, true);
  vertices_.insert(vertices_.end(),
                   {topLeft, bottomLeft, topRight, topRight, bottomLeft, bottomRight});
}

void MapQuads::addOpaque(const MapQuad& quad) {
  const std::uint32_t first = size();
  add(quad);
  addToRun(SpriteBlend::Opaque, TexelFilter::All, first);
}

void MapQuads::addBlended(const MapQuad& quad, SpriteBlend blend) {
  if (blend == SpriteBlend::Opaque) {
    addOpaque(quad);
    return;
  }
  const std::uint32_t plainStart = size();
  add(quad);
  addToRun(SpriteBlend::Opaque, TexelFilter::Plain, plainStart);
  MapQuad semi = quad;
  semi.color.a = blendAlpha(blend);
  const std::uint32_t semiStart = size();
  add(semi);
  addToRun(blend, TexelFilter::SemiTransparent, semiStart);
}

void MapQuads::addToRun(SpriteBlend blend, TexelFilter texels, std::uint32_t first) {
  if (runs_.empty() || runs_.back().blend != blend || runs_.back().texels != texels ||
      runs_.back().first + runs_.back().count != first) {
    runs_.push_back({.blend = blend, .texels = texels, .first = first, .count = 0});
  }
  runs_.back().count += 6;
}

std::optional<rhi::UploadAllocation> MapQuads::upload(DrawContext& context) {
  auto upload = context.upload().upload(std::span<const MapVertex>{vertices_});
  if (!upload && !uploadWarned_) {
    uploadWarned_ = true;
    core::logWarning(
        "map: no room in this frame's upload memory for {} bytes of vertices; the map is not drawn "
        "(logged once)",
        vertices_.size() * sizeof(MapVertex));
  }
  return upload;
}

void MapQuads::drawRuns(rhi::CommandList& commands, const MapPipelines& pipelines, MapPush push,
                        RunPart part) const {
  for (const MapRun& run : runs_) {
    if (part != RunPart::Whole && (run.blend == SpriteBlend::Opaque) != (part == RunPart::Solid)) {
      continue;
    }
    push.texels = static_cast<std::uint32_t>(run.texels);
    commands.bindPipeline(pipelines.of(run.blend));
    commands.pushConstants(push);
    commands.draw(run.count, run.first);
  }
}

} // namespace dwe::render
