#include <AssetsWebp.hpp>
#include <ContentId.hpp>
#include <CoreMessage.hpp>
#include <MapDocument.hpp>
#include <MapImages.hpp>
#include <MapLayerImages.hpp>
#include <VirtualFileSystem.hpp>

#include <map/MapLayerChecks.hpp>
#include <map/MapLayerGround.hpp>
#include <map/MapLayerHalving.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <future>
#include <iterator>
#include <set>
#include <span>

#include "messages.hpp"

namespace dwe::assets {

namespace {

constexpr std::string_view MapFolder = "map/";
constexpr std::string_view LayersLeaf = "/layers";

std::set<std::string> picturesOf(const MapLayers& layers) {
  std::set<std::string> names;
  for (const auto& hour : layers.hours) {
    if (hour) {
      names.insert({hour->picture, hour->relight});
    }
  }
  if (layers.cover) {
    names.insert(layers.cover->picture);
  }
  for (const MapLampLight& light : layers.lights) {
    names.insert(light.picture);
  }
  for (const MapPiece& piece : layers.pieces) {
    names.insert(piece.picture.begin(), piece.picture.end());
  }
  for (const auto* planes : {&layers.far, &layers.front}) {
    for (const MapPlane& plane : *planes) {
      names.insert(plane.picture.begin(), plane.picture.end());
    }
  }
  if (layers.water) {
    names.insert(layers.water->shore);
    names.insert(layers.water->bed.begin(), layers.water->bed.end());
  }
  if (layers.flows) {
    names.insert(layers.flows->mask);
    for (const MapFlow& flow : layers.flows->list) {
      names.insert(flow.picture.begin(), flow.picture.end());
    }
  }
  names.insert(layers.current);
  names.erase("");
  return names;
}

// Multiplies the colours of a picture by their alpha.
void multiplyByAlpha(Image& image) {
  constexpr std::uint32_t Whole = 0xFF;
  constexpr std::size_t PixelBytes = 4;
  for (std::size_t at = 0; at + PixelBytes <= image.pixels.size(); at += PixelBytes) {
    const auto alpha = std::to_integer<std::uint32_t>(image.pixels[at + 3]);
    for (std::size_t channel = at; alpha != Whole && channel < at + 3; ++channel) {
      const std::uint32_t value = std::to_integer<std::uint32_t>(image.pixels[channel]) * alpha;
      image.pixels[channel] = static_cast<std::byte>((value + (Whole / 2)) / Whole);
    }
  }
}

core::Result<Image> decodeLayer(std::span<const std::byte> bytes, bool numbers) {
  auto image = decodePicture(bytes);
  if (image && !numbers) {
    multiplyByAlpha(*image);
  }
  return image;
}

// Reads the files of one map's layers, from the renewed art or from the game's packs.
struct LayerFiles {
  const VirtualFileSystem& vfs;
  std::string_view mapId;
  MapArt art;

  [[nodiscard]] const AssetSource* find(const AssetId& id) const {
    return art == MapArt::Retail ? vfs.styled(id, MapArtStyle) : vfs.resolve(id);
  }
  [[nodiscard]] core::Result<std::vector<std::byte>> read(const AssetId& id) const {
    const AssetSource* source = find(id);
    // The game's packs tell an id that nothing has.
    return source == nullptr ? vfs.read(id) : vfs.read(*source);
  }
};

core::Result<void> decodePictures(const LayerFiles& files, MapLayerImages& images) {
  struct Decoding {
    std::string name;
    std::vector<std::byte> bytes;
    std::future<core::Result<Image>> image;
  };
  std::vector<Decoding> decoding;
  for (const std::string& name : picturesOf(images.layers)) {
    auto bytes = mapLayerPictureId(files.mapId, name).and_then([&files](const AssetId& id) {
      return files.read(id);
    });
    if (!bytes) {
      return core::fail(core::formatMessage(messages::LayerPicture, name, bytes.error().message));
    }
    decoding.push_back({.name = name, .bytes = std::move(*bytes), .image = {}});
  }
  for (Decoding& picture : decoding) {
    picture.image =
        std::async(std::launch::async,
                   [&bytes = picture.bytes, numbers = holdsNumbers(images.layers, picture.name)] {
                     return decodeLayer(bytes, numbers);
                   });
  }
  core::Result<void> done;
  for (Decoding& picture : decoding) {
    auto image = picture.image.get();
    if (image) {
      images.pictures.emplace_back(std::move(picture.name), std::move(*image));
    } else if (done) {
      done = core::fail(
          core::formatMessage(messages::LayerPicture, picture.name, image.error().message));
    }
  }
  return done;
}

// Layers without `hours` lie over the backgrounds the map is drawn with.
core::Result<void> groundOf(MapLayerImages& images, const VirtualFileSystem& vfs,
                            const MapDocument& document, MapArt art, const MapImages* drawn) {
  if (images.layers.hours[DayHour]) {
    return {};
  }
  const bool others = drawn != nullptr && art == MapArt::Classic && drawn->replacement &&
                      drawn->replacement->renewed;
  if (drawn != nullptr && !others) {
    takeGround(images, *drawn);
    return {};
  }
  return loadMapImages(vfs, document, art).transform([&images](const MapImages& own) {
    takeGround(images, own);
  });
}

// What the renewed art has of a map: its layers, or else its background.
const AssetSource* renewedOf(const VirtualFileSystem& vfs, const MapDocument& document,
                             const AssetId& layers) {
  const AssetSource* source = vfs.styled(layers, MapArtStyle);
  const auto& backgrounds = document.assets.backgrounds;
  return source != nullptr || backgrounds.empty() ? source
                                                  : vfs.styled(backgrounds.front().id, MapArtStyle);
}

} // namespace

glm::vec2 MapLayerImages::madeSize(std::string_view name) const {
  const Image& picture = *find(name);
  return glm::vec2{picture.width, picture.height} * (halved.contains(name) ? 2.0F : 1.0F);
}

glm::vec2 MapLayerImages::sizeOf(const MapPlane& plane) const {
  const Image& picture = *find(plane.picture[DayHour]);
  if (!plane.scale && sameShape(picture, mapSize)) {
    return mapSize;
  }
  return madeSize(plane.picture[DayHour]) / plane.scale.value_or(static_cast<float>(scale));
}

const Image* MapLayerImages::find(std::string_view name) const {
  const auto found = std::ranges::find(
      pictures, name, [](const auto& entry) { return std::string_view{entry.first}; });
  return found == pictures.end() ? nullptr : &found->second;
}

core::Result<AssetId> mapLayersId(std::string_view mapId) {
  return AssetId::parse(std::format("{}{}{}", MapFolder, contentAssetPath(mapId), LayersLeaf));
}

core::Result<AssetId> mapLayerPictureId(std::string_view mapId, std::string_view name) {
  return AssetId::parse(
      std::format("{}{}{}/{}", MapFolder, contentAssetPath(mapId), LayersLeaf, name));
}

std::optional<std::string> mapOfLayers(const AssetId& id) {
  std::string_view text = id.str();
  if (!text.starts_with(MapFolder) || !text.ends_with(LayersLeaf)) {
    return std::nullopt;
  }
  text.remove_prefix(MapFolder.size());
  text = text.substr(0, text.size() - std::min(LayersLeaf.size(), text.size()));
  return text.empty() ? std::nullopt : contentIdOfAssetPath(text);
}

core::Result<std::optional<MapLayerImages>> loadMapLayers(const VirtualFileSystem& vfs,
                                                          const MapDocument& document, MapArt art,
                                                          const MapImages* drawn,
                                                          LayerDetail detail) {
  const std::string_view mapId = mapAssetsOf(document);
  const auto id = mapLayersId(mapId);
  if (!id) {
    return std::nullopt;
  }
  const bool retail = art == MapArt::Retail;
  const bool styled = retail && vfs.styled(*id, MapArtStyle) != nullptr;
  const AssetSource* own = vfs.resolve(*id);
  const AssetSource* theirs = retail ? renewedOf(vfs, document, *id) : nullptr;
  // VirtualFileSystem::packs() goes from the bottom of the stack up.
  const bool over = own != nullptr && theirs != nullptr && &vfs.packOf(*own) > &vfs.packOf(*theirs);
  const LayerFiles files{
      .vfs = vfs, .mapId = mapId, .art = styled && !over ? MapArt::Retail : MapArt::Classic};
  if (files.find(*id) == nullptr) {
    return std::nullopt;
  }
  auto layers = files.read(*id).and_then([](const std::vector<std::byte>& text) {
    return parseMapLayers({reinterpret_cast<const char*>(text.data()), text.size()});
  });
  if (!layers) {
    return std::unexpected{layers.error()};
  }
  MapLayerImages images{.layers = std::move(*layers),
                        .mapSize = glm::vec2{document.tiles.width, document.tiles.height} *
                                   static_cast<float>(MapTileSize),
                        .renewed = styled || over};
  if (auto done = decodePictures(files, images); !done) {
    return std::unexpected{done.error()};
  }
  if (auto done = groundOf(images, vfs, document, files.art, drawn); !done) {
    return std::unexpected{done.error()};
  }
  images.scale =
      timesTheMap(*images.find(images.layers.hours[DayHour]->picture), images.mapSize).value_or(1);
  auto fits =
      checkObjects(images.layers, document).and_then([&] { return checkMapLayerImages(images); });
  if (!fits) {
    return std::unexpected{fits.error()};
  }
  if (detail == LayerDetail::Half) {
    halvePictures(images);
  }
  return images;
}

std::string layersNotUsed(std::string_view mapId, const core::Error& error) {
  return core::formatMessage(messages::LayersNotUsed, mapId, error.message);
}

core::Result<void> checkMapLayers(const VirtualFileSystem& vfs, const AssetId& id, MapArt art) {
  const std::optional<std::string> mapId = mapOfLayers(id);
  if (!mapId) {
    return {};
  }
  auto document = loadMapDocument(vfs, *mapId);
  if (!document) {
    return core::fail(core::formatMessage(messages::LayersOfMap, *mapId, document.error().message));
  }
  if (auto layers = loadMapLayers(vfs, *document, art); !layers) {
    return core::fail(core::formatMessage(messages::LayersOfMap, *mapId, layers.error().message));
  }
  return {};
}

bool hasOtherHours(const MapLayers& layers) {
  return std::ranges::any_of(layers.hours.begin() + 1, layers.hours.end(),
                             [](const auto& hour) { return hour.has_value(); });
}

bool relights(const MapLayers& layers) {
  return hasOtherHours(layers) &&
         std::ranges::all_of(layers.hours.begin() + 1, layers.hours.end(),
                             [](const auto& hour) { return !hour || !hour->relight.empty(); });
}

void addLayerHours(MapImages& images, const MapLayers& layers) {
  if (!hasOtherHours(layers)) {
    return;
  }
  for (std::size_t hour = 0; hour < MapHours.size(); ++hour) {
    const auto at = static_cast<std::ptrdiff_t>(hour);
    if (hour >= images.backgroundVariants.size() ||
        images.backgroundVariants[hour] != MapHours[hour]) {
      images.backgroundVariants.emplace(images.backgroundVariants.begin() + at, MapHours[hour]);
      const auto day = images.backgroundPalettes.front();
      images.backgroundPalettes.insert(images.backgroundPalettes.begin() + at, day);
    }
  }
}

} // namespace dwe::assets
