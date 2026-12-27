#include <map/MapBillboardQuads.hpp>
#include <map/MapGroundDrawer.hpp>
#include <map/MapLayerDrawer.hpp>

#include <array>
#include <span>
#include <utility>

namespace dwe::render {

using assets::MapSpriteSheet;

namespace {

std::array<glm::vec4, 4> cornersOf(const DepthLayerQuad& quad, const MapCamera& camera) {
  const glm::vec2 last = quad.position + quad.size;
  if (quad.part == nullptr && !quad.lying) {
    return backgroundCorners(camera, quad.position, last, quad.viewDepth);
  }
  const auto corner = [&](glm::vec2 pixel) {
    const glm::vec2 now =
        quad.part != nullptr ? movedWith(*quad.part, pixel, quad.part->middle) : pixel;
    return camera.backgroundToClip(now, quad.lying ? floorDepth(camera, now, quad.viewDepth)
                                                   : quad.viewDepth);
  };
  return {corner(quad.position), corner({last.x, quad.position.y}),
          corner({quad.position.x, last.y}), corner(last)};
}

} // namespace

void MapLayerDrawer::draw(DrawContext& context) {
  if (!content_->loaded()) {
    return;
  }
  const MapCamera& camera = view_->camera();
  kit_->quads.clear();
  addMarkers(camera);
  for (const MapBillboard& billboard : billboards_->items()) {
    addBillboard(kit_->quads, *billboards_, billboard, camera);
  }
  const MapHdSampling hd = hd_->sampling(context.extent());
  // A stage of its own has no depth layers of the map.
  if (!view_->staged()) {
    addDepthLayers(camera, hd);
  }
  const std::uint32_t barsStart = kit_->quads.size();
  addBars(camera);
  if (kit_->quads.empty()) {
    drawLayered(context, hd);
  } else {
    submit(context, hd, barsStart);
  }
}

void MapLayerDrawer::addMarkers(const MapCamera& camera) {
  const glm::mat4 viewProjection = camera.viewProjection();
  const glm::vec3 right{camera.view()[0][0], camera.view()[1][0], camera.view()[2][0]};
  const glm::uvec2 white{kit_->renderer.whiteTexture().index, NoPalette};
  const auto clip = [&viewProjection](glm::vec3 world) {
    return viewProjection * glm::vec4{world, 1.0F};
  };
  for (const MapMarker& marker : billboards_->markers()) {
    const glm::vec3 side =
        glm::normalize(glm::vec3{right.x, 0.0F, right.z}) * (marker.width * 0.5F);
    const glm::vec3 up{0.0F, marker.height, 0.0F};
    kit_->quads.addOpaque({.corners = {clip(marker.feet - side + up), clip(marker.feet + side + up),
                                       clip(marker.feet - side), clip(marker.feet + side)},
                           .uvMin = {0.0F, 0.0F},
                           .uvMax = {1.0F, 1.0F},
                           .textures = white,
                           .color = marker.color,
                           .sampling = {}});
  }
}

void MapLayerDrawer::addDepthLayers(const MapCamera& camera, const MapHdSampling& hd) {
  const std::span<const MapSpriteSheet::Placement> placements = content_->placements();
  for (const DepthLayerQuad& quad : layers_->quads()) {
    if (quad.sprite < placements.size() &&
        placements[quad.sprite].texture != MapSpriteSheet::NoTexture) {
      addLayerQuad(quad, placements[quad.sprite], camera, hd);
    }
  }
}

void MapLayerDrawer::addLayerQuad(const DepthLayerQuad& quad,
                                  const MapSpriteSheet::Placement& placement,
                                  const MapCamera& camera, const MapHdSampling& hd) {
  const MapSpriteTexture& texture = content_->sprites()[placement.texture];
  const QuadSampling sampling = layerSampling(quad, placement, hd);
  // Smoothed, a time-of-day sprite reads its colours resolved like the background's.
  const TextureId resolved = hd_->resolved().sprite(placement.texture);
  const glm::uvec2 textures =
      sampling.mode == Sampling::Smooth && resolved.valid()
          ? glm::uvec2{resolved.index, NoPalette}
          : glm::uvec2{texture.id.index,
                       texture.timeOfDayPalette ? colors_->texture().index : NoPalette};
  const glm::vec2 texel = glm::vec2{placement.texel} + quad.texel;
  const glm::vec2 texels = quad.part != nullptr ? quad.size : glm::vec2{placement.size};
  kit_->quads.addBlended({.corners = cornersOf(quad, camera),
                          .uvMin = texel / texture.size,
                          .uvMax = (texel + texels) / texture.size,
                          .textures = textures,
                          .color = glm::vec4{glm::vec3{colors_->shade()}, 1.0F},
                          .sampling = sampling},
                         quad.blend);
}

QuadSampling MapLayerDrawer::layerSampling(const DepthLayerQuad& quad,
                                           const MapSpriteSheet::Placement& placement,
                                           const MapHdSampling& hd) {
  if (!hd.smooth) {
    return QuadSampling{};
  }
  if (quad.size == glm::vec2{placement.size} &&
      content_->cutouts().isCutout(quad.sprite, quad.position)) {
    if (hd.screen) {
      return QuadSampling{.mode = Sampling::CutoutScreen};
    }
    const glm::vec2 size = content_->backgroundSize();
    return QuadSampling{.mode = Sampling::Cutout,
                        .source = hd.colors.index,
                        .sourceMin = quad.position / size,
                        .sourceMax = (quad.position + quad.size) / size,
                        .rect = {0.0F, 0.0F, size - 1.0F}};
  }
  return QuadSampling{
      .mode = Sampling::Smooth,
      .rect = {glm::vec2{placement.texel}, glm::vec2{placement.texel + placement.size} - 1.0F}};
}

void MapLayerDrawer::addBars(const MapCamera& camera) {
  const PixelRect inside = camera.backgroundRect();
  const glm::vec2 viewport = camera.viewportSize();
  const auto toClip = [viewport](glm::vec2 window) {
    return glm::vec4{(window / viewport * 2.0F) - 1.0F, 0.0F, 1.0F};
  };
  const std::array<std::pair<glm::vec2, glm::vec2>, 4> bars{{
      {{0.0F, 0.0F}, {viewport.x, inside.origin.y}},
      {{0.0F, inside.origin.y + inside.size.y}, viewport},
      {{0.0F, inside.origin.y}, {inside.origin.x, inside.origin.y + inside.size.y}},
      {{inside.origin.x + inside.size.x, inside.origin.y},
       {viewport.x, inside.origin.y + inside.size.y}},
  }};
  for (const auto& [min, max] : bars) {
    if (max.x > min.x && max.y > min.y) {
      kit_->quads.add(
          {.corners = {toClip(min), toClip({max.x, min.y}), toClip({min.x, max.y}), toClip(max)},
           .uvMin = {0.0F, 0.0F},
           .uvMax = {1.0F, 1.0F},
           .textures = {kit_->black.index, NoPalette},
           .color = glm::vec4{1.0F},
           .sampling = {}});
    }
  }
}

void MapLayerDrawer::submit(DrawContext& context, const MapHdSampling& hd,
                            std::uint32_t barsStart) {
  const auto upload = kit_->quads.upload(context);
  if (!upload) {
    return;
  }
  rhi::CommandList& commands = context.commands();
  commands.bindVertexBuffer(*upload);
  // The fade the background shows: sprites with clut -1 share its palette, as in the original.
  MapPush push = colorPush(*colors_, NearestSampling, colors_->fade().shown());
  push.screen = hd.screenTexture;
  push.screenShiftX = hd.screenShift.x;
  push.screenShiftY = hd.screenShift.y;
  push = withGrade(push, colors_->grade());
  if (layersShown()) {
    kit_->quads.drawRuns(commands, kit_->pipelines, push, RunPart::Solid);
    drawLayered(context, hd);
    commands.bindVertexBuffer(*upload);
    kit_->quads.drawRuns(commands, kit_->pipelines, push, RunPart::SeeThrough);
  } else {
    kit_->quads.drawRuns(commands, kit_->pipelines, push);
  }
  const std::uint32_t barVertices = kit_->quads.size() - barsStart;
  if (barVertices > 0) {
    push.texels = static_cast<std::uint32_t>(TexelFilter::All);
    push.grade.graded = 0;
    commands.bindVertexBuffer(*upload);
    commands.bindPipeline(kit_->pipelines.background);
    commands.pushConstants(push);
    commands.draw(barVertices, barsStart);
  }
}

bool MapLayerDrawer::layersShown() const {
  return layered_->loaded() && !view_->staged();
}

void MapLayerDrawer::drawLayered(DrawContext& context, const MapHdSampling& hd) {
  if (layersShown()) {
    layered_->drawOver(context, view_->mapCamera(), hd, colors_->shade());
  }
}

} // namespace dwe::render
