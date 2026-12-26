#include "MapWaterReader.hpp"

#include <array>
#include <string_view>
#include <utility>

#include "MapLayersValues.hpp"

namespace dwe::assets::layers {

using core::YamlNode;

namespace {

constexpr std::string_view ShoreKey = "shore";
constexpr std::string_view KindKey = "kind";
constexpr std::string_view LevelKey = "level";
constexpr std::string_view AlongKey = "along";
constexpr std::string_view SeedKey = "seed";
constexpr std::string_view FlowKey = "flow";
constexpr std::string_view GlintKey = "glint";
constexpr std::string_view StandsKey = "stands";
constexpr std::string_view CalmKey = "calm";
constexpr std::string_view BedKey = "bed";

constexpr std::array<std::pair<std::string_view, MapWaterKind>, 4> Kinds{
    {{"sea", MapWaterKind::Sea},
     {"lake", MapWaterKind::Lake},
     {"river", MapWaterKind::River},
     {"still", MapWaterKind::Still}}};

void readStands(YamlReader& reader, const YamlNode& list, MapWater& water) {
  for (const YamlNode& node : reader.sequence(list, StandsKey)) {
    const auto items = reader.sequence(node, "something that stands [x, y, radius]", 3);
    if (items.size() == 3) {
      water.stands.push_back({.position = {reader.number(items[0]), reader.number(items[1])},
                              .radius = reader.number(items[2])});
    }
  }
}

void readCalm(YamlReader& reader, const YamlNode& list, MapWater& water) {
  for (const YamlNode& node : reader.sequence(list, CalmKey)) {
    const auto items = reader.sequence(node, "a calm stretch [x0, y0, x1, y1]", 4);
    if (items.size() == 4) {
      water.calm.push_back({.first = {reader.number(items[0]), reader.number(items[1])},
                            .last = {reader.number(items[2]), reader.number(items[3])}});
    }
  }
}

} // namespace

MapWater readWater(YamlReader& reader, const YamlNode& node) {
  MapWater water;
  if (!reader.expectKeys(node, WaterKey, {ShoreKey, KindKey, LevelKey, AlongKey},
                         {SeedKey, FlowKey, GlintKey, StandsKey, CalmKey, BedKey})) {
    return water;
  }
  water.shore = pictureName(reader, reader.field(node, ShoreKey));
  water.kind = named(reader, reader.field(node, KindKey), Kinds);
  water.level = numberIn(reader, node, LevelKey, 0.0F, {-20.0F, 20.0F});
  water.along = numberIn(reader, node, AlongKey, 1.0F, {0.1F, 1000.0F});
  water.seed = static_cast<std::uint32_t>(numberIn(reader, node, SeedKey, 1.0F, {0.0F, 65535.0F}));
  if (const YamlNode* flow = optionalField(node, FlowKey)) {
    water.flow = pair(reader, *flow, FlowKey);
  }
  if (const YamlNode* glint = optionalField(node, GlintKey)) {
    water.glint = pair(reader, *glint, GlintKey);
  }
  if (const YamlNode* stands = optionalField(node, StandsKey)) {
    readStands(reader, *stands, water);
  }
  if (const YamlNode* calm = optionalField(node, CalmKey)) {
    readCalm(reader, *calm, water);
  }
  if (optionalField(node, BedKey) != nullptr) {
    water.bed = hourNames(reader, node, BedKey);
  } else if (water.kind == MapWaterKind::Sea) {
    reader.fail(node, "a sea needs its bed: the map without the water");
  }
  return water;
}

} // namespace dwe::assets::layers
