#include <map/MapLayeredPicture.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace dwe::render {

core::Result<void> MapLayeredPicture::load(const assets::MapLayerImages& images,
                                           const MapWaterShore& shore, const MapCamera& camera) {
  moved_ = {};
  auto loaded = scene_.load(images, shore, camera);
  living_->facings.hide();
  scene_.pieces.nameFacings(living_->facings);
  return loaded;
}

void MapLayeredPicture::update(double seconds, glm::vec2 player, const MapLayerInstances& objects,
                               const MapCamera& camera) {
  scene_.pieces.follow(objects, living_->switches);
  scene_.flows.boxes().follow(objects, living_->switches);
  scene_.falls.boxes().follow(objects, living_->switches);
  scene_.light.update(seconds, living_->switches);
  living_->facings.update(living_->look.living ? std::optional{seconds} : std::nullopt);
  const double before = moved_.ground;
  if (living_->look.living) {
    moved_.seconds += seconds;
    moved_.ground += living_->look.flow ? seconds : 0.0;
    scene_.pieces.update(seconds, player, living_->switches);
  }
  scene_.pieces.open(seconds, living_->standers, camera);
  scene_.water.update(before, moved_.ground, player);
  shown_.clearAt = player / scene_.mapSize;
  shown_.clearScale = scene_.mapSize / ClearRadius;
}

bool MapLayeredPicture::look(std::span<const double> hours, const MapCamera& camera) {
  // How long it has moved, unless nothing may.
  const auto moved = living_->look.living ? std::optional{moved_.ground} : std::nullopt;
  LayeredPush now = shown_;
  if (const MapDayLight* moment = living_->shownLight()) {
    scene_.light.apply(now, *moment, moved);
  } else {
    scene_.light.apply(now, hours, moved);
  }
  scene_.haze.name(now);
  const glm::vec2 centre = living_->look.cameraDepth
                               ? camera.scroll() + (camera.visibleSize() * 0.5F)
                               : scene_.mapSize * 0.5F;
  const PlaneView before =
      std::exchange(view_, {.centre = centre, .hours = now.weight, .seconds = moved.value_or(0.0)});
  const bool slid =
      scene_.far.size() > 0 &&
      (view_.centre != before.centre || (scene_.far.moving() && view_.seconds != before.seconds));
  const bool lit = now != shown_;
  shown_ = now;
  // Water that stops has to give the ground back.
  const bool stopped = std::exchange(moved_.flowed, flowing()) && !moved_.flowed;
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
    quads_.add(region, [&](glm::vec2 pixel) {
      vertex.uv = pixel / scene_.mapSize;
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
  std::vector<LayeredRegion> under;
  addParts(regions, scene_.current.boxes(), under);
  addParts(regions, scene_.flows.boxes().all(), under);
  addParts(regions, scene_.falls.boxes().all(), under);
  if (!under.empty() && !drawGround(context, under)) {
    return false;
  }
  const LayeredView view{.context = context,
                         .regions = regions,
                         .hours = shown_,
                         .seconds = moved_.ground,
                         .moon = living_->shownLight() ? living_->shownLight()->moon : 0.0F};
  if (!scene_.current.draw(view, pipelines_.current)) {
    return false;
  }
  if (scene_.water.loaded() && !scene_.water.draw(view, pipelines_.water)) {
    return false;
  }
  return scene_.flows.draw(view, pipelines_.flows) && scene_.falls.draw(view, pipelines_.falls);
}

void MapLayeredPicture::drawOver(DrawContext& context, const MapCamera& camera,
                                 const MapHdSampling& ground, float shade) {
  if (!ground.screen) {
    return;
  }
  const MapDayLight* const moment = living_->shownLight();
  const std::optional<HazeShown> haze =
      moment ? scene_.haze.shown(camera, shown_, moved_.seconds, moment->haze * shade)
             : std::nullopt;
  if (haze) {
    quads_.clear();
    scene_.haze.add(quads_, camera, *haze);
    quads_.draw(context, pipelines_.pieces, shown_);
  }
  scene_.cover.draw(context, camera, ground, pipelines_, shade, shown_, haze);
  if (living_->look.living && living_->look.flow) {
    scene_.grit.draw(context, camera, pipelines_.pieces, shown_, moved_.seconds, shade);
  }
  scene_.pieces.draw(context, camera, pipelines_, shown_, living_->facings, shade,
                     living_->look.living, haze);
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
  if (const MapDayLight* moment = living_->shownLight();
      moment != nullptr && moment->clouds > 0.0F) {
    scene_.clouds.add(quads_, region, moved_.seconds, moment->clouds);
  }
  for (std::size_t plane = 0; plane < scene_.front.size(); ++plane) {
    scene_.front.add(quads_, plane, region, view_, {shade, 1.0F}, LayerClears);
  }
  if (living_->look.living) {
    scene_.points.add(quads_, camera, shown_.weight, moved_.seconds, shade);
  }
  quads_.draw(context, pipelines_.over, shown_);
}

} // namespace dwe::render
