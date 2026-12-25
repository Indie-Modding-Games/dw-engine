#include <AssetsWebp.hpp>
#include <ContentId.hpp>
#include <CoreMessage.hpp>
#include <MapDocument.hpp>
#include <MapImages.hpp>
#include <MapLayerImages.hpp>
#include <VirtualFileSystem.hpp>

#include <map/MapLayerGround.hpp>

#include <algorithm>
#include <cmath>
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
  names.erase("");
  return names;
}

// The cover's red is a depth, the shore's channels are distances and the flows' a mask and a light:
// numbers, not colours.
bool holdsNumbers(const MapLayers& layers, std::string_view name) {
  return (layers.cover && layers.cover->picture == name) ||
         (layers.water && layers.water->shore == name) ||
         (layers.flows && layers.flows->mask == name);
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

// How many times a picture is as large as the map, when it is a whole number.
std::optional<std::uint32_t> timesTheMap(const Image& image, glm::vec2 map) {
  const auto width = static_cast<std::uint32_t>(map.x);
  const auto height = static_cast<std::uint32_t>(map.y);
  const std::uint32_t times = width == 0 ? 0 : image.width / width;
  return times >= 1 && times <= MaxLayerScale && image.width == width * times &&
                 image.height == height * times
             ? std::optional{times}
             : std::nullopt;
}

bool sameShape(const Image& image, glm::vec2 map) {
  return static_cast<float>(image.width) * map.y == static_cast<float>(image.height) * map.x;
}

core::Result<void> checkHours(const MapLayerImages& images) {
  const Image& day = *images.find(images.layers.hours[DayHour]->picture);
  const auto wrongSize = [&day](const std::string& name, const Image& image) {
    return core::fail(core::formatMessage(messages::LayerHourSize, name, image.width, image.height,
                                          day.width, day.height));
  };
  for (const auto& hour : images.layers.hours) {
    if (!hour) {
      continue;
    }
    const Image* whole = images.find(hour->picture);
    if (whole != nullptr && (whole->width != day.width || whole->height != day.height)) {
      return wrongSize(hour->picture, *whole);
    }
    const Image* light = images.find(hour->relight);
    if (light != nullptr && !sameShape(*light, images.mapSize)) {
      return wrongSize(hour->relight, *light);
    }
  }
  return {};
}

// Whatever lies over a ground that has a whole picture at some hour must know its own light then.
core::Result<void> checkNames(const MapLayers& layers, const MapHourNames& names) {
  for (std::size_t hour = 0; hour < names.size(); ++hour) {
    const auto& ground = layers.hours[hour];
    if (hour != DayHour && ground && ground->relight.empty() && names[hour].empty()) {
      return core::fail(
          core::formatMessage(messages::LayerNoHour, ground->picture, names[DayHour]));
    }
  }
  return {};
}

core::Result<void> checkPicturesOfHours(const MapLayers& layers) {
  for (const MapPiece& piece : layers.pieces) {
    if (auto fits = checkNames(layers, piece.picture); !fits) {
      return fits;
    }
  }
  for (const auto* planes : {&layers.far, &layers.front}) {
    for (const MapPlane& plane : *planes) {
      if (auto fits = checkNames(layers, plane.picture); !fits) {
        return fits;
      }
    }
  }
  if (layers.flows) {
    for (const MapFlow& flow : layers.flows->list) {
      if (auto fits = checkNames(layers, flow.picture); !fits) {
        return fits;
      }
    }
  }
  return layers.water && !layers.water->bed[DayHour].empty() ? checkNames(layers, layers.water->bed)
                                                             : core::Result<void>{};
}

core::Result<void> checkSheets(const MapLayerImages& images) {
  const auto scale = static_cast<float>(images.scale);
  for (const MapPiece& piece : images.layers.pieces) {
    const glm::vec2 from = piece.from.value_or(piece.position);
    const glm::ivec2 cells{piece.columns, (piece.frames + piece.columns - 1) / piece.columns};
    const glm::vec2 end = (from + piece.size * glm::vec2{cells}) * scale;
    for (const std::string& name : piece.picture) {
      if (name.empty()) {
        continue;
      }
      const Image& sheet = *images.find(name);
      if (from.x < 0.0F || from.y < 0.0F || end.x > static_cast<float>(sheet.width) + 0.5F ||
          end.y > static_cast<float>(sheet.height) + 0.5F) {
        return core::fail(core::formatMessage(messages::LayerPieceOutside, piece.position.x,
                                              piece.position.y, name, sheet.width, sheet.height,
                                              images.scale));
      }
    }
  }
  return {};
}

// A plane without an offset or a drift covers the map wherever the camera is.
core::Result<void> checkPlanes(const MapLayerImages& images) {
  constexpr glm::vec2 View{320.0F, 240.0F};
  for (const auto* planes : {&images.layers.far, &images.layers.front}) {
    for (const MapPlane& plane : *planes) {
      const glm::vec2 slides = glm::max(images.mapSize - View, glm::vec2{0.0F});
      const glm::vec2 least = images.mapSize + (slides * std::abs(1.0F - plane.factor));
      const glm::vec2 size = images.sizeOf(plane);
      const bool placed = plane.offset != glm::vec2{0.0F} || plane.drift != glm::vec2{0.0F};
      const bool wide = plane.repeat || size.x + 1.0F >= least.x;
      if (!placed && !(wide && size.y + 1.0F >= least.y)) {
        return core::fail(core::formatMessage(messages::LayerPlaneSmall, plane.picture[DayHour],
                                              size.x, size.y, least.x, least.y));
      }
      const float top = ((images.mapSize.y - size.y) * 0.5F) + plane.offset.y;
      if (plane.horizon && *plane.horizon >= top && *plane.horizon <= top + size.y) {
        return core::fail(core::formatMessage(messages::LayerPlaneHorizon, *plane.horizon,
                                              plane.picture[DayHour], top, top + size.y));
      }
    }
  }
  return {};
}

// Whether the mask shows something between two pixels of the map.
bool seenBetween(const Image& mask, float scale, glm::vec2 first, glm::vec2 last) {
  constexpr std::size_t PixelBytes = 4;
  const glm::ivec2 size{mask.width, mask.height};
  const glm::ivec2 low = glm::clamp(glm::ivec2{first * scale}, glm::ivec2{0}, size);
  const glm::ivec2 high = glm::clamp(glm::ivec2{glm::ceil(last * scale)}, glm::ivec2{0}, size);
  for (int row = low.y; row < high.y; ++row) {
    for (int column = low.x; column < high.x; ++column) {
      const auto texel = static_cast<std::size_t>((row * size.x) + column);
      if (mask.pixels[texel * PixelBytes] != std::byte{0}) {
        return true;
      }
    }
  }
  return false;
}

core::Result<void> checkFlows(const MapLayerImages& images) {
  if (!images.layers.flows) {
    return {};
  }
  const auto& [name, list] = *images.layers.flows;
  const Image& mask = *images.find(name);
  const auto scale = timesTheMap(mask, images.mapSize);
  if (!scale) {
    return core::fail(core::formatMessage(messages::LayerWrongSize, name, mask.width, mask.height,
                                          images.mapSize.x, images.mapSize.y, MaxLayerScale));
  }
  for (const MapFlow& flow : list) {
    const glm::vec2 last = flow.position + flow.size;
    if (!seenBetween(mask, static_cast<float>(*scale), flow.position, last)) {
      return core::fail(core::formatMessage(messages::LayerFlowUnseen, flow.picture[DayHour],
                                            flow.position.x, flow.position.y, name));
    }
  }
  return {};
}

// Layers without `hours` lie over the backgrounds the map is drawn with.
core::Result<void> groundOf(MapLayerImages& images, const VirtualFileSystem& vfs,
                            const MapDocument& document, MapArt art, const MapImages* drawn) {
  if (images.layers.hours[DayHour]) {
    return {};
  }
  if (drawn != nullptr) {
    takeGround(images, *drawn);
    return {};
  }
  return loadMapImages(vfs, document, art).transform([&images](const MapImages& own) {
    takeGround(images, own);
  });
}

core::Result<void> checkObjects(const MapLayers& layers, const MapDocument& document) {
  const std::size_t count = document.objects ? document.objects->instances.size() : 0;
  const auto missing = [count](std::string_view key, std::size_t object) {
    return core::fail(core::formatMessage(messages::LayerNoObject, key, object, count));
  };
  for (const std::size_t kept : layers.keeps) {
    if (kept >= count) {
      return missing("keeps", kept);
    }
  }
  for (const MapPiece& piece : layers.pieces) {
    for (const auto& object : {piece.object, piece.unless}) {
      if (object && *object >= count) {
        return missing("a piece", *object);
      }
    }
  }
  return {};
}

} // namespace

glm::vec2 MapLayerImages::sizeOf(const MapPlane& plane) const {
  const Image& picture = *find(plane.picture[DayHour]);
  if (!plane.scale && sameShape(picture, mapSize)) {
    return mapSize;
  }
  return glm::vec2{picture.width, picture.height} / plane.scale.value_or(static_cast<float>(scale));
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
                                                          const MapImages* drawn) {
  const std::string_view mapId = mapAssetsOf(document);
  const auto id = mapLayersId(mapId);
  if (!id) {
    return std::nullopt;
  }
  const bool renewed = art == MapArt::Retail && vfs.styled(*id, MapArtStyle) != nullptr;
  const LayerFiles files{
      .vfs = vfs, .mapId = mapId, .art = renewed ? MapArt::Retail : MapArt::Classic};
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
                        .renewed = renewed};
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

core::Result<void> checkMapLayerImages(const MapLayerImages& images) {
  const std::string& dayName = images.layers.hours[DayHour]->picture;
  const Image& day = *images.find(dayName);
  if (!timesTheMap(day, images.mapSize)) {
    return core::fail(core::formatMessage(messages::LayerWrongSize, dayName, day.width, day.height,
                                          images.mapSize.x, images.mapSize.y, MaxLayerScale));
  }
  if (images.layers.cover) {
    const std::string& name = images.layers.cover->picture;
    const Image& cover = *images.find(name);
    if (!timesTheMap(cover, images.mapSize)) {
      return core::fail(core::formatMessage(messages::LayerWrongSize, name, cover.width,
                                            cover.height, images.mapSize.x, images.mapSize.y,
                                            MaxLayerScale));
    }
  }
  for (const MapLampLight& light : images.layers.lights) {
    const Image& lamps = *images.find(light.picture);
    if (!sameShape(lamps, images.mapSize)) {
      return core::fail(core::formatMessage(messages::LayerHourSize, light.picture, lamps.width,
                                            lamps.height, day.width, day.height));
    }
  }
  if (images.layers.water) {
    const std::string& name = images.layers.water->shore;
    const Image& shore = *images.find(name);
    if (!timesTheMap(shore, images.mapSize)) {
      return core::fail(core::formatMessage(messages::LayerWrongSize, name, shore.width,
                                            shore.height, images.mapSize.x, images.mapSize.y,
                                            MaxLayerScale));
    }
  }
  return checkHours(images)
      .and_then([&images] { return checkPicturesOfHours(images.layers); })
      .and_then([&images] { return checkSheets(images); })
      .and_then([&images] { return checkPlanes(images); })
      .and_then([&images] { return checkFlows(images); });
}

} // namespace dwe::assets
