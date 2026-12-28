#include <CoreLog.hpp>
#include <RenderMapScene.hpp>

#include <map/LampMoments.hpp>
#include <map/MapSmallPicture.hpp>

#include <utility>

namespace dwe::render {

bool timeOfDayChangesAt(std::int32_t hour, const TimeOfDaySchedule& schedule) {
  return hour == schedule.dayStart || hour == schedule.duskStart || hour == schedule.nightStart;
}

glm::vec3 timeOfDayLightScale(TimeOfDay time, bool fixedTimeOfDay,
                              const TimeOfDaySchedule& schedule) {
  if (fixedTimeOfDay || time == TimeOfDay::Day) {
    return glm::vec3{1.0F};
  }
  return time == TimeOfDay::Dusk ? schedule.duskLight : schedule.nightLight;
}

TimeOfDay timeOfDayAt(std::int32_t hour, const TimeOfDaySchedule& schedule) {
  if (hour >= schedule.duskStart && hour < schedule.nightStart) {
    return TimeOfDay::Dusk;
  }
  if (hour < schedule.dayStart || hour >= schedule.nightStart) {
    return TimeOfDay::Night;
  }
  return TimeOfDay::Day;
}

bool MapSceneData::keepsTime(bool fixedTimeOfDay) const {
  return fixedTimeOfDay && !(layers && assets::hasOtherHours(layers->layers));
}

bool MapSceneData::relights() const {
  return layers && assets::relights(layers->layers);
}

std::size_t MapSceneData::backgroundVariant(TimeOfDay time, bool fixedTimeOfDay) const {
  const auto variant = static_cast<std::size_t>(time);
  // map.c: updateTimeOfDay shows the first palette on maps with the fixed-time flag (0x40 of their
  // MAP_ENTRIES flags).
  return fixedTimeOfDay || variant >= images.backgroundPalettes.size() ? 0 : variant;
}

void MapSceneData::lightGround() {
  ground = images.finished ? MapGroundLight::of(images, layers, camera.backgroundSize)
                           : MapGroundLight{};
}

namespace {

// A map whose layers cannot be read shows its plain background, and so does one whose pictures the
// player replaced. The renewed backgrounds go with the renewed layers only.
void loadLayers(const assets::VirtualFileSystem& vfs, MapSceneData& scene, assets::MapArt art,
                assets::LayerDetail detail) {
  const bool renewed = scene.images.replacement && scene.images.replacement->renewed;
  if (scene.images.replacement && !renewed) {
    return;
  }
  auto layers = assets::loadMapLayers(vfs, scene.document, art, &scene.images, detail);
  if (!layers) {
    core::logWarning("{}", assets::layersNotUsed(scene.document.id, layers.error()));
    return;
  }
  if (*layers && (!renewed || (*layers)->renewed)) {
    // The layers have the whole picture.
    scene.images.replacement.reset();
    assets::addLayerHours(scene.images, (*layers)->layers);
    scene.images.finished = true;
    scene.layers = std::move(**layers);
    scene.renewed = scene.layers->renewed;
    if (scene.layers->layers.water) {
      scene.shore = MapWaterShore::takenFrom(*scene.layers);
    }
    if (scene.layers->layers.water || scene.layers->layers.flows ||
        !scene.layers->layers.current.empty() || scene.relights()) {
      MapWaterShore::addNoise(*scene.layers);
    }
    if (scene.relights()) {
      addLampMoments(*scene.layers);
    }
  }
}

} // namespace

core::Result<MapSceneData> loadMapSceneData(const assets::VirtualFileSystem& vfs,
                                            std::string_view mapId) {
  return loadMapSceneData(vfs, mapId, {}, assets::MapArt::Classic);
}

core::Result<MapSceneData> loadMapSceneData(const assets::VirtualFileSystem& vfs,
                                            std::string_view mapId,
                                            std::span<const assets::MapPatchText> extra,
                                            assets::MapArt art, assets::LayerDetail detail) {
  auto document = assets::loadMapDocument(vfs, mapId, extra);
  if (!document) {
    return std::unexpected{document.error()};
  }
  auto images = assets::loadMapImages(vfs, *document, art);
  if (!images) {
    return std::unexpected{images.error()};
  }
  MapSceneData scene{.document = std::move(*document),
                     .camera = {},
                     .images = std::move(*images),
                     .layers = std::nullopt,
                     .shore = {}};
  scene.camera = mapCameraDesc(scene.document);
  scene.renewed = scene.images.replacement && scene.images.replacement->renewed;
  loadLayers(vfs, scene, art, detail);
  scene.lightGround();
  scene.smallPicture = smallPictureOf(scene);
  return scene;
}

} // namespace dwe::render
