#include <MapGroundLight.hpp>
#include <RenderHdSceneryWrap.hpp>

#include <map/MapHdDrawer.hpp>

namespace dwe::render {

namespace {

// The light of a map without layers: how much of each hour is shown.
LayeredPush plainLight(std::span<const double> hours) {
  LayeredPush light;
  MapLayeredLight{}.apply(light, hours, std::nullopt);
  return light;
}

} // namespace

std::optional<TextureScene> MapHdDrawer::scene() const {
  if (!parts_.content.loaded() || !parts_.hd.active() || parts_.view.staged() ||
      !parts_.target.texture().valid() || !parts_.hd.resolved().background().valid()) {
    return std::nullopt;
  }
  return TextureScene{.target = parts_.target.texture(), .drawers = drawers_, .keep = true};
}

std::optional<glm::vec3> MapHdDrawer::groundLight(glm::vec3 feet) const {
  const auto place = parts_.view.mapCamera().projectToBackground(feet);
  if (!place || parts_.ground.empty()) {
    return std::nullopt;
  }
  return parts_.ground.at(place->pixel, parts_.layered.loaded()
                                            ? parts_.layered.shown()
                                            : plainLight(parts_.colors.fade().shownWeights()));
}

glm::vec2 MapHdDrawer::lampSide(glm::vec3 feet) const {
  const auto place = parts_.view.mapCamera().projectToBackground(feet);
  return place && !parts_.ground.empty() && parts_.layered.loaded()
             ? parts_.ground.lampSide(place->pixel, parts_.layered.shown())
             : glm::vec2{0.0F};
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
  if (parts_.layered.loaded()) {
    drawLayered(context, regions);
    return;
  }
  if (regions.empty()) {
    return;
  }
  MapQuads& quads = parts_.kit.quads;
  quads.clear();
  for (const LayeredRegion& region : wrapped(regions)) {
    addQuad(region);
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

void MapHdDrawer::drawLayered(DrawContext& context, std::span<const glm::ivec4> regions) {
  MapLayeredPicture& layered = parts_.layered;
  if (!regions.empty() && !layered.drawGround(context, wrapped(regions))) {
    parts_.target.invalidate();
    return;
  }
  if (!layered.flowing()) {
    return;
  }
  const rhi::Extent extent = parts_.target.extent();
  const glm::ivec4 all{0, 0, static_cast<int>(extent.width), static_cast<int>(extent.height)};
  if (!layered.drawWater(context, wrapped({&all, 1}))) {
    parts_.target.invalidate();
  }
}

// Each region is the scaled background's pixels region + shift; they wrap around the target, so a
// region is drawn in up to four pieces.
std::vector<LayeredRegion> MapHdDrawer::wrapped(std::span<const glm::ivec4> regions) const {
  const rhi::Extent extent = parts_.target.extent();
  const glm::ivec2 size{static_cast<int>(extent.width), static_cast<int>(extent.height)};
  const glm::ivec2 shift = parts_.target.shift();
  const glm::vec2 targetSize{size};
  const float scale = parts_.view.mapCamera().scale();
  std::vector<LayeredRegion> pieces;
  for (const glm::ivec4& region : regions) {
    for (const glm::ivec3& across : hdWrappedSpan(region.x + shift.x, region.z + shift.x, size.x)) {
      for (const glm::ivec3& down : hdWrappedSpan(region.y + shift.y, region.w + shift.y, size.y)) {
        pieces.push_back(
            {.clipMin = glm::vec2{across.y, down.y} / targetSize * 2.0F - 1.0F,
             .clipMax = glm::vec2{across.y + across.z, down.y + down.z} / targetSize * 2.0F - 1.0F,
             .pixelMin = glm::vec2{across.x, down.x} / scale,
             .pixelMax = glm::vec2{across.x + across.z, down.x + down.z} / scale});
      }
    }
  }
  std::erase_if(pieces, [](const LayeredRegion& piece) {
    return glm::any(glm::greaterThanEqual(piece.pixelMin, piece.pixelMax));
  });
  return pieces;
}

// The background's colours filtered there, unshaded: the background and the cut-outs shade what
// they read. Alpha keeps each pixel's class, 0 where nothing is drawn (the shader gives 0 past the
// background's edges, where a pixel of the target may still hold another one).
void MapHdDrawer::addQuad(const LayeredRegion& region) {
  const glm::vec2 background = parts_.content.backgroundSize();
  const float depth = MapCamera::depthBufferValue(MapFarClip);
  parts_.kit.quads.add({.corners = {glm::vec4{region.clipMin, depth, 1.0F},
                                    glm::vec4{region.clipMax.x, region.clipMin.y, depth, 1.0F},
                                    glm::vec4{region.clipMin.x, region.clipMax.y, depth, 1.0F},
                                    glm::vec4{region.clipMax, depth, 1.0F}},
                        .uvMin = region.pixelMin / background,
                        .uvMax = region.pixelMax / background,
                        .textures = glm::uvec2{parts_.hd.resolved().background().index, NoPalette},
                        .color = glm::vec4{1.0F},
                        .sampling = {.mode = parts_.upscale.ready() ? Sampling::UpscaledPrefilter
                                                                    : Sampling::Prefilter,
                                     .rect = {0.0F, 0.0F, background - 1.0F}}});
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
