#include "MapFlowsReader.hpp"

#include <format>

#include "MapLayersValues.hpp"

namespace dwe::assets::layers {

using core::YamlNode;

namespace {

constexpr std::string_view MaskKey = "mask";
constexpr std::string_view FallsKey = "falls";
constexpr std::string_view WhirlsKey = "whirls";
constexpr std::string_view FallLengthKey = "length";
constexpr std::string_view CentreKey = "centre";
constexpr std::string_view RadiusKey = "radius";
constexpr std::string_view EyeKey = "eye";
constexpr float LongestFall = 4096.0F;
constexpr float FastestFall = 2000.0F;
constexpr float FastestWhirl = 0.25F;

MapFlow readFall(YamlReader& reader, const YamlNode& node) {
  MapFlow fall;
  if (!reader.expectKeys(node, "a fall", {PictureKey, "box", SpeedKey},
                         {FallLengthKey, ObjectKey, UnlessKey, AfterKey, BeforeKey})) {
    return fall;
  }
  fall.picture = hourNames(reader, node);
  readBox(reader, node, fall.position, fall.size);
  fall.speed = numberIn(reader, node, SpeedKey, 0.0F, {0.0F, FastestFall});
  fall.length = numberIn(reader, node, FallLengthKey, fall.size.y, {1.0F, LongestFall});
  fall.tie = tieOf(reader, node, "a fall");
  return fall;
}

// Whether the eye is nearer the middle than the rim, which is what makes it a funnel seen from
// above.
bool eyeInside(const MapWhirl& whirl) {
  const glm::vec2 away = (whirl.eye - whirl.centre) / whirl.radius;
  return glm::dot(away, away) < 1.0F;
}

MapFlow readWhirl(YamlReader& reader, const YamlNode& node) {
  MapFlow flow;
  if (!reader.expectKeys(node, "a whirl", {CentreKey, RadiusKey, SpeedKey},
                         {EyeKey, ObjectKey, UnlessKey, AfterKey, BeforeKey})) {
    return flow;
  }
  MapWhirl whirl{.centre = pair(reader, reader.field(node, CentreKey), CentreKey),
                 .radius = pair(reader, reader.field(node, RadiusKey), RadiusKey)};
  const YamlNode* eye = optionalField(node, EyeKey);
  whirl.eye = eye != nullptr ? pair(reader, *eye, EyeKey) : whirl.centre;
  if (whirl.radius.x <= 0.0F || whirl.radius.y <= 0.0F) {
    reader.fail(node, "the radius of a whirl is over 0");
  } else if (!eyeInside(whirl)) {
    reader.fail(node, "the eye of a whirl is inside its rim");
  }
  flow.position = whirl.centre - whirl.radius;
  flow.size = whirl.radius * 2.0F;
  flow.speed = numberIn(reader, node, SpeedKey, 0.0F, {-FastestWhirl, FastestWhirl});
  flow.whirl = whirl;
  flow.tie = tieOf(reader, node, "a whirl");
  return flow;
}

} // namespace

MapFlows readFlows(YamlReader& reader, const YamlNode& node) {
  MapFlows flows;
  if (!reader.expectKeys(node, FlowsKey, {MaskKey}, {FallsKey, WhirlsKey})) {
    return flows;
  }
  flows.mask = pictureName(reader, reader.field(node, MaskKey));
  if (const YamlNode* falls = optionalField(node, FallsKey)) {
    for (const YamlNode& fall : reader.sequence(*falls, FallsKey)) {
      flows.list.push_back(readFall(reader, fall));
    }
  }
  if (const YamlNode* whirls = optionalField(node, WhirlsKey)) {
    for (const YamlNode& whirl : reader.sequence(*whirls, WhirlsKey)) {
      flows.list.push_back(readWhirl(reader, whirl));
    }
  }
  if (flows.list.empty() || flows.list.size() > MaxMapFlows) {
    reader.fail(node, std::format("a map has 1 to {} falls and whirls, and this one {}",
                                  MaxMapFlows, flows.list.size()));
  }
  return flows;
}

} // namespace dwe::assets::layers
