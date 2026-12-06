#include <RenderHdSceneryWrap.hpp>

#include <map/MapHdDrawer.hpp>

namespace dwe::render {

std::optional<TextureScene> MapHdDrawer::scene() const {
  if (!parts_.content.loaded() || !parts_.hd.active() || parts_.view.staged() ||
      !parts_.target.texture().valid() || !parts_.hd.resolved().background().valid()) {
    return std::nullopt;
  }
  return TextureScene{.target = parts_.target.texture(), .drawers = drawers_, .keep = true};
}

void MapHdDrawer::draw(DrawContext& context) {
  const TextureId colors = parts_.hd.resolved().background();
  if (!parts_.content.loaded() || !parts_.hd.active() || parts_.view.staged() || !colors.valid() ||
      context.extent() != parts_.target.extent()) {
    return;
  }
  // Colours still waiting for the upload memory are filtered again once they are there.
  const std::vector<glm::ivec4> regions =
      parts_.target.takeRegions(parts_.kit.renderer.textureWritePending(colors));
  if (regions.empty()) {
    return;
  }
  MapQuads& quads = parts_.kit.quads;
  quads.clear();
  for (const glm::ivec4& region : regions) {
    addRegion(region);
  }
  const auto upload = quads.upload(context);
  if (!upload) {
    parts_.target.invalidate();
    return;
  }
  rhi::CommandList& commands = context.commands();
  commands.bindPipeline(parts_.kit.pipelines.background);
  commands.pushConstants(push());
  commands.bindVertexBuffer(*upload);
  commands.draw(quads.size());
}

// Each region is the scaled background's pixels region + shift; they wrap around the target, so a
// region is drawn in up to four pieces, each a quad over the target's pixels it covers. The
// background's colours filtered there, unshaded: the background and the cut-outs shade what they
// read. Alpha keeps each pixel's class, 0 where nothing is drawn (the shader gives 0 past the
// background's edges, where a pixel of the target may still hold another one).
void MapHdDrawer::addRegion(glm::ivec4 region) {
  const rhi::Extent extent = parts_.target.extent();
  const glm::ivec2 size{static_cast<int>(extent.width), static_cast<int>(extent.height)};
  const glm::ivec2 shift = parts_.target.shift();
  const glm::vec2 targetSize{size};
  const glm::vec2 background = parts_.content.backgroundSize();
  const float scale = parts_.view.mapCamera().scale();
  const float depth = MapCamera::depthBufferValue(MapFarClip);
  const QuadSampling sampling{.mode = parts_.upscale.ready() ? Sampling::UpscaledPrefilter
                                                             : Sampling::Prefilter,
                              .rect = {0.0F, 0.0F, background - 1.0F}};
  const glm::uvec2 textures{parts_.hd.resolved().background().index, NoPalette};
  for (const glm::ivec3& across : hdWrappedSpan(region.x + shift.x, region.z + shift.x, size.x)) {
    for (const glm::ivec3& down : hdWrappedSpan(region.y + shift.y, region.w + shift.y, size.y)) {
      if (across.z <= 0 || down.z <= 0) {
        continue;
      }
      const glm::vec2 targetMin = glm::vec2{across.y, down.y} / targetSize * 2.0F - 1.0F;
      const glm::vec2 targetMax =
          glm::vec2{across.y + across.z, down.y + down.z} / targetSize * 2.0F - 1.0F;
      const glm::vec2 scaledMin{across.x, down.x};
      const glm::vec2 scaledMax{across.x + across.z, down.x + down.z};
      parts_.kit.quads.add({.corners = {glm::vec4{targetMin, depth, 1.0F},
                                        glm::vec4{targetMax.x, targetMin.y, depth, 1.0F},
                                        glm::vec4{targetMin.x, targetMax.y, depth, 1.0F},
                                        glm::vec4{targetMax, depth, 1.0F}},
                            .uvMin = scaledMin / scale / background,
                            .uvMax = scaledMax / scale / background,
                            .textures = textures,
                            .color = glm::vec4{1.0F},
                            .sampling = sampling});
    }
  }
}

MapPush MapHdDrawer::push() const {
  MapPush push{.pixelsPerTexel = parts_.view.mapCamera().scale(),
               .fade = 1.0F,
               .texels = static_cast<std::uint32_t>(TexelFilter::All)};
  if (parts_.upscale.ready()) {
    push.upscaled = parts_.upscale.textures().push(parts_.colors.fade().shownWeights());
  }
  return push;
}

} // namespace dwe::render
