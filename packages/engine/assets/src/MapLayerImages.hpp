#pragma once

#include <AssetId.hpp>
#include <AssetsImage.hpp>
#include <CoreError.hpp>
#include <CoreMath.hpp>
#include <MapLayers.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::assets {

class VirtualFileSystem;
struct MapDocument;
struct MapImages;
enum class MapArt : std::uint8_t;

// How large a map's pictures are kept: as they were made, or with the sides of the fine ones
// halved, where memory is short.
enum class LayerDetail : std::uint8_t { Whole, Half };

// A map's layers with their pictures decoded, each one once.
struct MapLayerImages {
  MapLayers layers;
  // The map's size in background pixels, and how many of the day's picture go in one.
  glm::vec2 mapSize{0.0F};
  std::uint32_t scale = 1;
  // Colours multiplied by their alpha; the cover, the shore and the flows' mask, which hold
  // numbers, as they are.
  std::vector<std::pair<std::string, Image>> pictures{};
  // Those with half the sides they were made with (LayerDetail::Half).
  std::set<std::string, std::less<>> halved{};
  // Whether they are the renewed art's, or those of a pack over it, which are drawn as that art is.
  bool renewed = false;

  [[nodiscard]] const Image* find(std::string_view name) const;
  // The sides a picture was made with, which the places in it are counted in; it must be here.
  [[nodiscard]] glm::vec2 madeSize(std::string_view name) const;
  // A plane's size in background pixels. Without a scale, a picture of the map's shape lies over
  // it, and any other has the day picture's pixels.
  [[nodiscard]] glm::vec2 sizeOf(const MapPlane& plane) const;
};

// The largest day picture, in pixels per background pixel.
inline constexpr std::uint32_t MaxLayerScale = 6;

// The layers.yaml of a map, and the picture `name` of its layers folder. `mapId` is the map whose
// folder has its images (mapAssetsOf).
core::Result<AssetId> mapLayersId(std::string_view mapId);
core::Result<AssetId> mapLayerPictureId(std::string_view mapId, std::string_view name);
// The map a layers.yaml belongs to, or nothing for any other asset.
std::optional<std::string> mapOfLayers(const AssetId& id);

// Reads the layers of a map and decodes their pictures, several at a time: those of the renewed art
// where it is chosen and has them and no pack over it has its own, or the game's. Nothing when the
// map has none. Fails, naming the picture, when one is missing, does not decode or does not fit the
// map. Layers without `hours` lie over the backgrounds the map is drawn with: `drawn`, or read here
// when it is null.
core::Result<std::optional<MapLayerImages>> loadMapLayers(const VirtualFileSystem& vfs,
                                                          const MapDocument& document, MapArt art,
                                                          const MapImages* drawn = nullptr,
                                                          LayerDetail detail = LayerDetail::Whole);

// What the log says of a map whose layers could not be read.
std::string layersNotUsed(std::string_view mapId, const core::Error& error);

// Whether the layers.yaml with this id belongs to a map and its pictures are all there and fit;
// true for any other asset.
core::Result<void> checkMapLayers(const VirtualFileSystem& vfs, const AssetId& id, MapArt art);

// Whether they show more than the day.
[[nodiscard]] bool hasOtherHours(const MapLayers& layers);
// Whether they show the other hours through light pictures alone.
[[nodiscard]] bool relights(const MapLayers& layers);

// Gives a layered map's reduced picture a palette per hour, the day's where it has none, so that
// the time of day changes and fades as on any other map.
void addLayerHours(MapImages& images, const MapLayers& layers);

// Whether the pictures fit the map and each other.
core::Result<void> checkMapLayerImages(const MapLayerImages& images);

} // namespace dwe::assets
