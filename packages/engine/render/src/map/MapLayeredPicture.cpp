#include <map/MapLayeredPicture.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace dwe::render {

namespace {

// How far from the player, in background pixels, the front planes are whole again.
constexpr float ClearRadius = 85.0F;
} // namespace

core::Result<void> MapLayeredPicture::load(const assets::MapLayerImages& images,
                                           const MapWaterShore& shore, const MapCamera& camera) {
  seconds_ = 0.0;
  auto loaded = scene_.load(images, shore, camera);
  living_->facings.hide();
  scene_.pieces.nameFacings(living_->facings);
  return loaded;
}

void MapLayeredPicture::update(double seconds, glm::vec2 player, const MapLayerInstances& objects) {
  scene_.pieces.follow(objects);
  scene_.light.update(seconds, living_->switches);
  living_->facings.update(living_->look.living ? std::optional{seconds} : std::nullopt);
  const double before = seconds_;
  if (living_->look.living) {
    seconds_ += seconds;
    scene_.pieces.update(seconds, player, living_->switches);
  }
  scene_.water.update(before, seconds_, player);
  shown_.clearAt = player / scene_.mapSize;
  shown_.clearScale = scene_.mapSize / ClearRadius;
}

bool MapLayeredPicture::look(std::span<const double> hours, const MapCamera& camera) {
  LayeredPush now = shown_;
  scene_.light.apply(now, hours, moved());
  const glm::vec2 centre = living_->look.cameraDepth
                               ? camera.scroll() + (camera.visibleSize() * 0.5F)
                               : scene_.mapSize * 0.5F;
  const PlaneView before = std::exchange(
      view_, {.centre = centre, .hours = now.weight, .seconds = moved().value_or(0.0)});
  const bool slid =
      scene_.far.size() > 0 &&
      (view_.centre != before.centre || (scene_.far.moving() && view_.seconds != before.seconds));
  const bool lit = now != shown_;
  shown_ = now;
  // Water that stops has to give the ground back.
  const bool stopped = std::exchange(flowed_, flowing()) && !flowed_;
  return lit || slid || stopped;
}

bool MapLayeredPicture::drawGround(DrawContext& context, std::span<const LayeredRegion> regions) {
  quads_.clear();
  // What is farthest is drawn whole, and the rest over it.
  for (std::size_t plane = 0; plane < scene_.far.size(); ++plane) {
    for (const LayeredRegion& region : regions) {
      scene_.far.add(quads_, plane, region, view_, glm::vec2{1.0F},
                     plane == 0 ? std::uint32_t{LayerSolid} : 0U);
    }
  }
  LayeredVertex vertex{.pictures = scene_.light.ground()};
  vertex.pictures.w |= scene_.far.size() == 0 ? std::uint32_t{LayerSolid} : 0U;
  for (const LayeredRegion& region : regions) {
    quads_.add(region.clipMin, region.clipMax, [&](glm::vec2 corner) {
      vertex.uv = glm::mix(region.pixelMin, region.pixelMax, corner) / scene_.mapSize;
      vertex.place = vertex.uv;
      return vertex;
    });
  }
  const auto upload = quads_.upload(context);
  if (!upload) {
    return false;
  }
  const auto count = static_cast<std::uint32_t>(regions.size() * MapLayeredQuads::QuadVertices);
  rhi::CommandList& commands = context.commands();
  commands.bindVertexBuffer(*upload);
  commands.bindPipeline(pipelines_.base);
  commands.pushConstants(shown_);
  commands.draw(count);
  if (quads_.size() > count) {
    commands.bindPipeline(pipelines_.over);
    commands.pushConstants(shown_);
    commands.draw(quads_.size() - count, count);
  }
  return true;
}

bool MapLayeredPicture::drawWater(DrawContext& context, std::span<const LayeredRegion> regions) {
  // The edges of what flows are soft, and lie over the ground and not over themselves.
  const std::vector<LayeredRegion> under = scene_.flows.under(regions);
  if (!under.empty() && !drawGround(context, under)) {
    return false;
  }
  if (scene_.water.loaded() &&
      !scene_.water.draw(context, regions, pipelines_.water, shown_, seconds_)) {
    return false;
  }
  return scene_.flows.draw(context, regions, pipelines_.flows, shown_, seconds_);
}

void MapLayeredPicture::drawOver(DrawContext& context, const MapCamera& camera,
                                 const MapHdSampling& ground, float shade) {
  if (!ground.screen) {
    return;
  }
  scene_.cover.draw(context, camera, ground, pipelines_, shade);
  scene_.pieces.draw(context, camera, pipelines_, shown_, living_->facings, shade,
                     living_->look.living);
  scene_.cover.hide(context, pipelines_);
}

void MapLayeredPicture::drawFront(DrawContext& context, const MapCamera& camera, float shade) {
  quads_.clear();
  // Only over the map: a window may show more than it.
  const glm::vec2 first = glm::max(camera.scroll(), glm::vec2{0.0F});
  const glm::vec2 last = glm::min(camera.scroll() + camera.visibleSize(), scene_.mapSize);
  const LayeredRegion region{.clipMin = glm::vec2{camera.backgroundToClip(first, MapNearClip)},
                             .clipMax = glm::vec2{camera.backgroundToClip(last, MapNearClip)},
                             .pixelMin = first,
                             .pixelMax = last};
  for (std::size_t plane = 0; plane < scene_.front.size(); ++plane) {
    scene_.front.add(quads_, plane, region, view_, {shade, 1.0F}, LayerClears);
  }
  if (living_->look.living) {
    scene_.points.add(quads_, camera, shown_.weight, seconds_, shade);
  }
  quads_.draw(context, pipelines_.over, shown_);
}

} // namespace dwe::render
