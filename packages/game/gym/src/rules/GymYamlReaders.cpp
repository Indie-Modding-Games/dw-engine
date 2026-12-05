#include "rules/GymYamlReaders.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::game::gym::yaml {

Point readPoint(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, "a point", {"x", "z"})) {
    return {};
  }
  return {.x = reader.integer<std::int32_t>(reader.field(node, "x")),
          .z = reader.integer<std::int32_t>(reader.field(node, "z"))};
}

ObjectMove readMove(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, "an object move", {"x", "y"})) {
    return {};
  }
  return {.x = reader.integer<std::int32_t>(reader.field(node, "x")),
          .y = reader.integer<std::int32_t>(reader.field(node, "y"))};
}

// A whole number of at least one: the course divides by it.
std::int32_t readPositive(YamlReader& reader, const YamlNode& node) {
  const auto frames = reader.integer<std::int32_t>(node);
  if (reader.ok() && frames < 1) {
    reader.fail(node, "the number must be 1 or more");
  }
  return frames;
}

CloudLine readCloud(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, "a cloud line", {"every", "x", "z", "dx", "dz", "count"})) {
    return {};
  }
  return {.everyFrames = readPositive(reader, reader.field(node, "every")),
          .start = {.x = reader.integer<std::int32_t>(reader.field(node, "x")),
                    .z = reader.integer<std::int32_t>(reader.field(node, "z"))},
          .step = {.x = reader.integer<std::int32_t>(reader.field(node, "dx")),
                   .z = reader.integer<std::int32_t>(reader.field(node, "dz"))},
          .count = reader.integer<std::int32_t>(reader.field(node, "count"))};
}

ObjectGroup readGroup(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, "map objects", {"first", "count"})) {
    return {};
  }
  return {.first = reader.integer<std::int32_t>(reader.field(node, "first")),
          .count = reader.integer<std::int32_t>(reader.field(node, "count"))};
}

// Without y, the point is at the partner's height.
Point3 readPoint3(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, "a point", {"x", "z"}, {"y"})) {
    return {};
  }
  const auto y = reader.optionalInteger<std::int32_t>(node, "y");
  return {.x = reader.integer<std::int32_t>(reader.field(node, "x")),
          .y = y.value_or(0),
          .z = reader.integer<std::int32_t>(reader.field(node, "z")),
          .atPartnerHeight = !y.has_value()};
}

// An optional group of map objects: none when the key is missing.

bool readOptionalFlag(YamlReader& reader, const YamlNode& node, std::string_view key,
                      bool otherwise) {
  const YamlNode* value = node.find(key);
  return value == nullptr ? otherwise : reader.boolean(*value);
}

std::vector<Point3> readPoints3(YamlReader& reader, const YamlNode& node) {
  std::vector<Point3> points;
  for (const YamlNode& point : reader.sequence(node, "the points")) {
    points.push_back(readPoint3(reader, point));
  }
  return points;
}

std::int32_t integerOf(YamlReader& reader, const YamlNode& node, std::string_view key) {
  return reader.integer<std::int32_t>(reader.field(node, key));
}

ObjectGroup readOptionalGroup(YamlReader& reader, const YamlNode& node, std::string_view key) {
  const YamlNode* group = node.find(key);
  return group == nullptr ? ObjectGroup{} : readGroup(reader, *group);
}

std::vector<std::int32_t> readIntegers(YamlReader& reader, const YamlNode& node,
                                       std::string_view what) {
  const auto items = reader.sequence(node, what);
  std::vector<std::int32_t> values(items.size());
  std::ranges::transform(items, values.begin(), [&reader](const YamlNode& item) {
    return reader.integer<std::int32_t>(item);
  });
  return values;
}

SpeciesAnimation readSpeciesAnimation(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, "a species' punch", {"animation", "frames"})) {
    return {};
  }
  return {.animation = integerOf(reader, node, "animation"),
          .frames = readPositive(reader, reader.field(node, "frames"))};
}

} // namespace dwe::game::gym::yaml
