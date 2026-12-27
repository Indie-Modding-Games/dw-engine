#pragma once

#include <AssetsImage.hpp>
#include <AssetsMapPatch.hpp>
#include <CoreError.hpp>
#include <MapCamera.hpp>
#include <MapDocument.hpp>
#include <MapGroundLight.hpp>
#include <MapImages.hpp>
#include <MapLayerImages.hpp>
#include <MapWaterShore.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace dwe::assets {
class VirtualFileSystem;
}

namespace dwe::render {

// The time of day a map's background shows (map.c: updateTimeOfDay): the index of its palette
// variant.
enum class TimeOfDay : std::uint8_t {
  Day = 0,
  Dusk = 1,
  Night = 2,
};

// When each time of day starts and what it does to a map's lights. The values are game rules: the
// game reads them from its field rules (map.c: updateTimeOfDay).
struct TimeOfDaySchedule {
  std::int32_t dayStart = 0;
  std::int32_t duskStart = 0;
  std::int32_t nightStart = 0;
  glm::vec3 duskLight{1.0F};
  glm::vec3 nightLight{1.0F};
};

// The time of day at an hour of the game's clock, 0-23.
TimeOfDay timeOfDayAt(std::int32_t hour, const TimeOfDaySchedule& schedule);

// Whether the background changes palette at the start of this hour: map.c: renderMap starts the
// fade only at the exact hours a time of day starts, on maps without a fixed time of day.
bool timeOfDayChangesAt(std::int32_t hour, const TimeOfDaySchedule& schedule);

// What the time of day does to a map's three lights (map.c: updateTimeOfDay). Maps with a fixed
// time of day keep them whole.
glm::vec3 timeOfDayLightScale(TimeOfDay time, bool fixedTimeOfDay,
                              const TimeOfDaySchedule& schedule);

// Everything the map renderer needs from a map, read through the VFS: the document, its camera, and
// its images (the background as indices with one palette per variant, and the resolved sprite
// sheet).
struct MapSceneData {
  assets::MapDocument document;
  MapCameraDesc camera;
  assets::MapImages images;
  // The map's finished picture in layers, drawn in place of the images' background.
  std::optional<assets::MapLayerImages> layers;
  // Where their water meets the land, if they have any.
  MapWaterShore shore;
  // Whether the renewed art draws it, or a pack over that art: only then its props and doors are
  // that art's too.
  bool renewed = false;
  // How lit its ground is from place to place, if it is renewed.
  MapGroundLight ground{};

  // The map by day, small and opaque, for the minimap (map/MapSmallPicture.hpp).
  assets::Image smallPicture{};

  // Reads it, once what the map is drawn with is known.
  void lightGround();

  // Whether the map keeps one light whatever the hour: the map table says so, and its layers bring
  // no other hour.
  [[nodiscard]] bool keepsTime(bool fixedTimeOfDay) const;

  // Whether its light can go little by little from hour to hour (MapDayLight): one picture, relit.
  [[nodiscard]] bool relights() const;

  // The palette variant to show: the time of day's, or the first one for maps with a fixed time of
  // day or without that variant.
  [[nodiscard]] std::size_t backgroundVariant(TimeOfDay time, bool fixedTimeOfDay) const;
};

// Loads a map by id (`map/<id>/data`, its backgrounds and its texture pages:
// assets::loadMapImages).
core::Result<MapSceneData> loadMapSceneData(const assets::VirtualFileSystem& vfs,
                                            std::string_view mapId);
// The same with more patches applied last (assets::loadMapDocument's `extra`) and with the
// backgrounds of an art, its layers' pictures as large as `detail` says.
core::Result<MapSceneData>
loadMapSceneData(const assets::VirtualFileSystem& vfs, std::string_view mapId,
                 std::span<const assets::MapPatchText> extra, assets::MapArt art,
                 assets::LayerDetail detail = assets::LayerDetail::Whole);

} // namespace dwe::render
