#include <CoreMessage.hpp>
#include <MapDocument.hpp>
#include <MapFallFoot.hpp>
#include <MapLayerImages.hpp>

#include <map/MapLayerChecks.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>

#include "../messages.hpp"

namespace dwe::assets {

namespace {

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
      if (auto fits = checkNames(layers, flow.picture); !flow.whirl && !fits) {
        return fits;
      }
    }
  }
  return layers.water && !layers.water->bed[DayHour].empty() ? checkNames(layers, layers.water->bed)
                                                             : core::Result<void>{};
}

core::Result<void> checkSheets(const MapLayerImages& images) {
  for (const MapPiece& piece : images.layers.pieces) {
    const float scale = piece.scale.value_or(static_cast<float>(images.scale));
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
                                              scale));
      }
    }
  }
  return {};
}

core::Result<void> checkJets(const MapLayerImages& images) {
  for (const MapPiece& piece : images.layers.pieces) {
    for (const MapJet& jet : piece.jets) {
      const glm::vec2 first = glm::min(glm::vec2{jet.from.x, jet.top}, jet.to - jet.lands);
      const glm::vec2 last = glm::max(jet.from, jet.to + jet.lands);
      if (first.x < 0.0F || first.y < 0.0F || last.x > images.mapSize.x ||
          last.y > images.mapSize.y) {
        return core::fail(core::formatMessage(messages::LayerJetOutside, jet.from.x, jet.from.y));
      }
    }
  }
  return {};
}

core::Result<void> checkGrit(const MapLayerImages& images) {
  for (const MapGrit& grit : images.layers.grit) {
    if (grit.from.x < 0.0F || grit.from.y < 0.0F || grit.from.x >= images.mapSize.x ||
        grit.from.y + grit.falls > images.mapSize.y) {
      return core::fail(core::formatMessage(messages::LayerGritOutside, grit.from.x, grit.from.y));
    }
  }
  return {};
}

// They may fly out of the picture, and never start or sit out of it.
core::Result<void> checkInsects(const MapLayerImages& images) {
  const auto outside = [&images](glm::vec2 place) {
    return place.x < 0.0F || place.y < 0.0F || place.x > images.mapSize.x ||
           place.y > images.mapSize.y;
  };
  for (const MapInsects& insects : images.layers.insects) {
    if (outside(insects.at) || std::ranges::any_of(insects.rests, outside)) {
      return core::fail(
          core::formatMessage(messages::LayerInsectsOutside, insects.at.x, insects.at.y));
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
      return core::fail(core::formatMessage(messages::LayerFlowUnseen,
                                            flow.whirl ? "whirl" : "fall", flow.position.x,
                                            flow.position.y, name));
    }
  }
  return {};
}

} // namespace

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
  const auto fits = [&](std::string_view what, const MapTie& tie) -> core::Result<void> {
    for (const auto& object : {tie.object, tie.unless}) {
      if (object && *object >= count) {
        return missing(what, *object);
      }
    }
    return {};
  };
  for (const MapPiece& piece : layers.pieces) {
    if (auto known = fits("a piece", piece.tie); !known) {
      return known;
    }
  }
  if (layers.flows) {
    for (const MapFlow& flow : layers.flows->list) {
      if (auto known = fits(flow.whirl ? "a whirl" : "a fall", flow.tie); !known) {
        return known;
      }
    }
  }
  return {};
}

namespace {

core::Result<void> checkCurrent(const MapLayerImages& images) {
  const std::string& name = images.layers.current;
  if (name.empty()) {
    return {};
  }
  const Image& current = *images.find(name);
  if (timesTheMap(current, images.mapSize)) {
    return {};
  }
  return core::fail(core::formatMessage(messages::LayerWrongSize, name, current.width,
                                        current.height, images.mapSize.x, images.mapSize.y,
                                        MaxLayerScale));
}

} // namespace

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
      .and_then([&images] { return checkJets(images); })
      .and_then([&images] { return checkGrit(images); })
      .and_then([&images] { return checkInsects(images); })
      .and_then([&images] { return checkPlanes(images); })
      .and_then([&images] { return checkFlows(images); })
      .and_then([&images] { return checkCurrent(images); })
      .and_then([&images] { return checkFallFeet(images); });
}

} // namespace dwe::assets
