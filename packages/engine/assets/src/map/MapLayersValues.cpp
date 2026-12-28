#include "MapLayersValues.hpp"

#include <cstddef>
#include <format>

namespace dwe::assets::layers {

using core::YamlNode;

namespace {

bool isPictureName(std::string_view name) {
  return !name.empty() && std::ranges::all_of(name, [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
  });
}

float numberWithin(YamlReader& reader, const YamlNode& node, std::string_view key,
                   glm::vec2 range) {
  const float value = reader.number(node);
  if (reader.ok() && !(value >= range.x && value <= range.y)) {
    reader.fail(node, std::format("{} is {}, not from {} to {}", key, value, range.x, range.y));
  }
  return value;
}

} // namespace

const YamlNode* optionalField(const YamlNode& mapping, std::string_view key) {
  return mapping.isMapping() ? mapping.find(key) : nullptr;
}

float numberIn(YamlReader& reader, const YamlNode& mapping, std::string_view key, float fallback,
               glm::vec2 range) {
  const YamlNode* node = optionalField(mapping, key);
  return node == nullptr ? fallback : numberWithin(reader, *node, key, range);
}

std::optional<std::int32_t> triggerOf(YamlReader& reader, const core::YamlNode& mapping,
                                      std::string_view key) {
  const core::YamlNode* node = optionalField(mapping, key);
  if (node == nullptr) {
    return std::nullopt;
  }
  const auto trigger = reader.integer<std::int32_t>(*node);
  if (reader.ok() && trigger < 0) {
    reader.fail(*node, "a trigger is 0 or more");
  }
  return trigger;
}

MapTie tieOf(YamlReader& reader, const core::YamlNode& mapping, std::string_view what) {
  MapTie tie;
  if (const core::YamlNode* object = optionalField(mapping, ObjectKey)) {
    tie.object = reader.integer<std::size_t>(*object);
  }
  if (const core::YamlNode* unless = optionalField(mapping, UnlessKey)) {
    tie.unless = reader.integer<std::size_t>(*unless);
    if (reader.ok() && tie.unless == tie.object) {
      reader.fail(*unless, std::format("{} cannot show with a sprite and without it", what));
    }
  }
  tie.after = triggerOf(reader, mapping, AfterKey);
  tie.before = triggerOf(reader, mapping, BeforeKey);
  if (reader.ok() && tie.after && tie.after == tie.before) {
    reader.fail(mapping, std::format("{} cannot show both before and after a trigger", what));
  }
  return tie;
}

glm::vec2 pair(YamlReader& reader, const YamlNode& node, std::string_view what) {
  const auto items = reader.sequence(node, what, 2);
  return items.size() == 2 ? glm::vec2{reader.number(items[0]), reader.number(items[1])}
                           : glm::vec2{0.0F};
}

void readBox(YamlReader& reader, const YamlNode& mapping, glm::vec2& position, glm::vec2& size) {
  const YamlNode& node = reader.field(mapping, "box");
  const auto items = reader.sequence(node, "box [x, y, width, height]", 4);
  if (items.size() != 4) {
    return;
  }
  position = {reader.number(items[0]), reader.number(items[1])};
  size = {reader.number(items[2]), reader.number(items[3])};
  if (reader.ok() && (size.x <= 0.0F || size.y <= 0.0F)) {
    reader.fail(node, "the box is empty");
  }
}

std::string pictureName(YamlReader& reader, const YamlNode& node) {
  std::string name = reader.text(node);
  if (reader.ok() && !isPictureName(name)) {
    reader.fail(node, std::format("'{}' is not the name of a picture of the layers folder: lower "
                                  "case letters, digits and _, without folder or extension",
                                  name));
  }
  return name;
}

MapHourNames hourNames(YamlReader& reader, const YamlNode& mapping, std::string_view key) {
  MapHourNames names;
  const YamlNode& node = reader.field(mapping, key);
  if (!node.isMapping()) {
    names[DayHour] = pictureName(reader, node);
    return names;
  }
  if (!reader.expectKeys(node, "a picture per hour", {MapHours[0]}, {MapHours[1], MapHours[2]})) {
    return names;
  }
  for (std::size_t hour = 0; hour < MapHours.size(); ++hour) {
    if (const YamlNode* name = node.find(MapHours[hour])) {
      names[hour] = pictureName(reader, *name);
    }
  }
  return names;
}

PerHour<float> hourNumbers(YamlReader& reader, const YamlNode& mapping, std::string_view key,
                           float fallback, float high) {
  PerHour<float> values{};
  const YamlNode* node = optionalField(mapping, key);
  if (node == nullptr) {
    values.fill(fallback);
    return values;
  }
  if (!node->isMapping()) {
    values.fill(numberWithin(reader, *node, key, {0.0F, high}));
    return values;
  }
  if (reader.expectKeys(*node, key, {}, {MapHours[0], MapHours[1], MapHours[2]})) {
    // An hour that is not named goes on as the one before.
    float before = 0.0F;
    for (std::size_t hour = 0; hour < MapHours.size(); ++hour) {
      before = numberIn(reader, *node, MapHours[hour], before, {0.0F, high});
      values[hour] = before;
    }
  }
  return values;
}

PerHour<bool> hourList(YamlReader& reader, const YamlNode& node) {
  PerHour<bool> hours{};
  for (const YamlNode& item : reader.sequence(node, HoursKey)) {
    const std::string name = reader.text(item);
    const auto found = std::ranges::find(MapHours, name);
    if (found == MapHours.end()) {
      reader.fail(item, std::format("'{}' is not an hour: day, dusk or night", name));
      break;
    }
    hours[static_cast<std::size_t>(found - MapHours.begin())] = true;
  }
  return hours;
}

} // namespace dwe::assets::layers
