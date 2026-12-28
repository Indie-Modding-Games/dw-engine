#include "map/MapReadAhead.hpp"

#include <Field.hpp>
#include <MapLiving.hpp>
#include <MapRenderer.hpp>
#include <VirtualFileSystem.hpp>

#include <chrono>
#include <utility>

#include "scene/FieldCore.hpp"

namespace dwe::app {

bool MapReadAhead::start(const assets::VirtualFileSystem& files, std::string_view mapId,
                         assets::MapArt art) {
  if (!allowed_ || (reading_ && reading_->map == mapId && reading_->art == art)) {
    return false;
  }
  reading_ = Reading{.map = std::string{mapId},
                     .art = art,
                     .coming = std::async(std::launch::async,
                                          [&files, map = std::string{mapId}, art] {
                                            return render::loadMapSceneData(files, map, {}, art);
                                          }),
                     .scene = std::nullopt};
  return true;
}

void MapReadAhead::upload(render::MapLayeredTextures& into) {
  if (!reading_) {
    return;
  }
  if (!reading_->scene) {
    if (reading_->coming.wait_for(std::chrono::seconds{0}) != std::future_status::ready) {
      return;
    }
    reading_->scene = reading_->coming.get();
  }
  const core::Result<render::MapSceneData>& scene = *reading_->scene;
  if (scene && scene->layers) {
    into.loadNext(*scene->layers);
  }
}

std::optional<core::Result<render::MapSceneData>> MapReadAhead::take(std::string_view mapId,
                                                                     assets::MapArt art) {
  auto reading = std::exchange(reading_, std::nullopt);
  if (!reading || reading->map != mapId || reading->art != art) {
    return std::nullopt;
  }
  return reading->scene ? std::move(reading->scene) : reading->coming.get();
}

void readAhead(FieldCore& core) {
  const auto coming = core.field->transition().mapComing();
  if (!coming) {
    return;
  }
  render::MapLayeredTextures& pictures = core.mapRenderer->living().coming;
  if (core.readAhead.start(*core.files, *coming, core.shown.art)) {
    pictures.release();
  }
  core.readAhead.upload(pictures);
}

} // namespace dwe::app
