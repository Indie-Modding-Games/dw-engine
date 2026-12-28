#include <CoreYaml.hpp>
#include <MapLayers.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>

#include "map/MapFlowsReader.hpp"
#include "map/MapGritReader.hpp"
#include "map/MapInsectsReader.hpp"
#include "map/MapLayersPieces.hpp"
#include "map/MapLayersValues.hpp"
#include "map/MapWaterReader.hpp"

namespace dwe::assets {

using core::YamlNode;
using namespace layers;

namespace {

constexpr std::string_view LayersContext = "map layers";
constexpr std::string_view RelightKey = "relight";
constexpr std::string_view TopKey = "top";
constexpr std::string_view CoverKey = "cover";
constexpr std::string_view KeepsKey = "keeps";
constexpr std::string_view NearKey = "near";
constexpr std::string_view FarKey = "far";
constexpr std::string_view LayerLightsKey = "lights";
constexpr std::string_view LightIdKey = "id";
constexpr std::string_view StrengthKey = "strength";
constexpr std::string_view FlickerKey = "flicker";
constexpr std::string_view OnKey = "on";
constexpr std::string_view ApartKey = "apart";
constexpr std::string_view PiecesKey = "pieces";
constexpr std::string_view FrontKey = "front";
constexpr std::string_view WaterPointsKey = "points";
constexpr std::string_view CurrentKey = "current";
constexpr std::string_view FallingKey = "falling";
constexpr float MaxLampStrength = 8.0F;

MapHourPicture readHour(YamlReader& reader, const YamlNode& node, bool day) {
  MapHourPicture hour;
  if (day) {
    if (reader.expectKeys(node, "the day with its picture", {PictureKey})) {
      hour.picture = pictureName(reader, reader.field(node, PictureKey));
    }
    return hour;
  }
  const bool whole = optionalField(node, PictureKey) != nullptr;
  if (!(whole ? reader.expectKeys(node, "an hour with its picture", {PictureKey},
                                  {RelightKey, TopKey})
              : reader.expectKeys(node, "an hour seen through a light picture", {RelightKey},
                                  {TopKey}))) {
    return hour;
  }
  if (whole) {
    hour.picture = pictureName(reader, reader.field(node, PictureKey));
  }
  if (const YamlNode* light = optionalField(node, RelightKey)) {
    hour.relight = pictureName(reader, *light);
    hour.top = numberIn(reader, node, TopKey, 1.0F, {1.0F, MaxRelightTop});
  }
  return hour;
}

void readHours(YamlReader& reader, const YamlNode& node, MapLayers& layers) {
  if (!reader.expectKeys(node, HoursKey, {MapHours[0]}, {MapHours[1], MapHours[2]})) {
    return;
  }
  for (std::size_t hour = 0; hour < MapHours.size(); ++hour) {
    if (const YamlNode* entry = node.find(MapHours[hour])) {
      layers.hours[hour] = readHour(reader, *entry, hour == DayHour);
    }
  }
}

MapCover readCover(YamlReader& reader, const YamlNode& node) {
  MapCover cover;
  if (!reader.expectKeys(node, CoverKey, {PictureKey, NearKey, FarKey})) {
    return cover;
  }
  cover = {.picture = pictureName(reader, reader.field(node, PictureKey)),
           .near = reader.number(reader.field(node, NearKey)),
           .far = reader.number(reader.field(node, FarKey))};
  if (reader.ok() && !(cover.near > 0.0F && cover.near < cover.far)) {
    reader.fail(node, "near must be over 0 and under far");
  }
  return cover;
}

MapLampLight readLight(YamlReader& reader, const YamlNode& node) {
  MapLampLight light;
  if (!reader.expectKeys(node, "a light", {LightIdKey, PictureKey},
                         {StrengthKey, FlickerKey, SpeedKey, OnKey, ApartKey, TriggerKey})) {
    return light;
  }
  light.id = reader.text(reader.field(node, LightIdKey));
  light.picture = pictureName(reader, reader.field(node, PictureKey));
  light.strength = hourNumbers(reader, node, StrengthKey, 1.0F, MaxLampStrength);
  light.flicker = numberIn(reader, node, FlickerKey, 0.0F, {0.0F, 1.0F});
  light.speed = numberIn(reader, node, SpeedKey, 1.0F, {0.0F, 20.0F});
  if (const YamlNode* on = optionalField(node, OnKey)) {
    light.on = reader.boolean(*on);
  }
  if (const YamlNode* apart = optionalField(node, ApartKey)) {
    light.apart = reader.boolean(*apart);
  }
  light.trigger = triggerOf(reader, node);
  return light;
}

void readKeeps(YamlReader& reader, const YamlNode& list, MapLayers& layers) {
  for (const YamlNode& node : reader.sequence(list, KeepsKey)) {
    layers.keeps.push_back(reader.integer<std::size_t>(node));
  }
  if (!layers.cover) {
    reader.fail(list, "only a map with a cover leaves its sprites out");
  }
}

void readLights(YamlReader& reader, const YamlNode& list, MapLayers& layers) {
  for (const YamlNode& node : reader.sequence(list, LayerLightsKey)) {
    MapLampLight light = readLight(reader, node);
    if (std::ranges::contains(layers.lights, light.id, &MapLampLight::id)) {
      reader.fail(node, std::format("the light '{}' is twice", light.id));
      return;
    }
    layers.lights.push_back(std::move(light));
  }
  if (layers.lights.size() > MaxLampLights) {
    reader.fail(list, std::format("{} lights, more than {}: join the ones that never change apart",
                                  layers.lights.size(), MaxLampLights));
  }
}

} // namespace

core::Result<MapLayers> parseMapLayers(std::string_view yaml) {
  auto document = readYamlDocument(yaml, LayersContext, LayersContext, {},
                                   {HoursKey, CoverKey, KeepsKey, LayerLightsKey, PiecesKey, FarKey,
                                    FrontKey, WaterPointsKey, GritKey, InsectsKey, WaterKey,
                                    FlowsKey, CurrentKey, FallingKey});
  if (!document) {
    return std::unexpected{document.error()};
  }
  YamlReader& reader = document->reader;
  const YamlNode& root = document->root;
  MapLayers layers;
  if (const YamlNode* hours = optionalField(root, HoursKey)) {
    readHours(reader, *hours, layers);
  }
  if (const YamlNode* cover = optionalField(root, CoverKey)) {
    layers.cover = readCover(reader, *cover);
  }
  if (const YamlNode* keeps = optionalField(root, KeepsKey)) {
    readKeeps(reader, *keeps, layers);
  }
  if (const YamlNode* lights = optionalField(root, LayerLightsKey)) {
    readLights(reader, *lights, layers);
  }
  if (const YamlNode* pieces = optionalField(root, PiecesKey)) {
    layers.pieces = readPieces(reader, *pieces);
  }
  if (const YamlNode* far = optionalField(root, FarKey)) {
    layers.far = readPlanes(reader, *far);
  }
  if (const YamlNode* front = optionalField(root, FrontKey)) {
    layers.front = readPlanes(reader, *front);
  }
  if (const YamlNode* points = optionalField(root, WaterPointsKey)) {
    layers.points = readPoints(reader, *points);
  }
  if (const YamlNode* grit = optionalField(root, GritKey)) {
    layers.grit = readGrit(reader, *grit);
  }
  if (const YamlNode* insects = optionalField(root, InsectsKey)) {
    layers.insects = readInsects(reader, *insects);
  }
  if (const YamlNode* water = optionalField(root, WaterKey)) {
    layers.water = readWater(reader, *water);
  }
  if (const YamlNode* flows = optionalField(root, FlowsKey)) {
    layers.flows = readFlows(reader, *flows);
  }
  if (const YamlNode* current = optionalField(root, CurrentKey);
      current != nullptr && reader.expectKeys(*current, CurrentKey, {PictureKey})) {
    layers.current = pictureName(reader, reader.field(*current, PictureKey));
  }
  layers.falling = numberIn(reader, root, FallingKey, layers.falling, {0.0F, 1.0F});
  return reader.finish(std::move(layers), LayersContext);
}

} // namespace dwe::assets
