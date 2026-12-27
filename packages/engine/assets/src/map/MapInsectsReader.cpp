#include "MapInsectsReader.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <utility>

#include "MapLayersValues.hpp"

namespace dwe::assets::layers {

using core::YamlNode;

namespace {

constexpr std::string_view InsectKindKey = "kind";
constexpr std::string_view AtKey = "at";
constexpr std::string_view ReachKey = "reach";
constexpr std::string_view InsectCountKey = "count";
constexpr std::string_view InsectSizeKey = "size";
constexpr std::string_view InsectDepthKey = "depth";
constexpr std::string_view InsectFootKey = "foot";
constexpr std::string_view ColoursKey = "colours";
constexpr std::string_view RestsKey = "rests";
constexpr glm::vec2 InsectSizeRange{0.5F, 40.0F};
constexpr std::array InsectKinds{
    std::pair{std::string_view{"moth"}, MapInsectKind::Moth},
    std::pair{std::string_view{"fly"}, MapInsectKind::Fly},
    std::pair{std::string_view{"butterfly"}, MapInsectKind::Butterfly},
    std::pair{std::string_view{"dragonfly"}, MapInsectKind::Dragonfly},
    std::pair{std::string_view{"bat"}, MapInsectKind::Bat},
};

std::optional<glm::vec3> colourFrom(std::string_view text) {
  constexpr std::string_view Example = "#rrggbb";
  constexpr int Hexadecimal = 16;
  constexpr std::uint32_t ByteMask = 0xFF;
  std::uint32_t value = 0;
  const bool isLong = text.size() == Example.size() && text.starts_with('#');
  const char* end = text.data() + text.size();
  if (!isLong || std::from_chars(text.data() + 1, end, value, Hexadecimal).ptr != end) {
    return std::nullopt;
  }
  return glm::vec3{(value >> 16U) & ByteMask, (value >> 8U) & ByteMask, value & ByteMask} /
         static_cast<float>(ByteMask);
}

glm::vec3 readColour(YamlReader& reader, const YamlNode& node) {
  const std::string text = reader.text(node);
  const auto colour = colourFrom(text);
  if (reader.ok() && !colour) {
    reader.fail(node, std::format("'{}' is not a colour, \"#rrggbb\"", text));
  }
  return colour.value_or(glm::vec3{1.0F});
}

template <typename Read>
auto readChoices(YamlReader& reader, const YamlNode& mapping, std::string_view key, Read read) {
  std::vector<decltype(read(mapping))> choices;
  const YamlNode* list = optionalField(mapping, key);
  if (list == nullptr) {
    return choices;
  }
  for (const YamlNode& node : reader.sequence(*list, key)) {
    choices.push_back(read(node));
  }
  if (reader.ok() && choices.size() > MaxInsectChoices) {
    reader.fail(*list, std::format("{} {}, more than {}", choices.size(), key, MaxInsectChoices));
  }
  return choices;
}

void readInsectDepth(YamlReader& reader, const YamlNode& node, MapInsects& insects) {
  if (const YamlNode* depth = optionalField(node, InsectDepthKey)) {
    insects.depth = reader.number(*depth);
  }
  if (const YamlNode* foot = optionalField(node, InsectFootKey)) {
    insects.foot = pair(reader, *foot, InsectFootKey);
  }
  if (reader.ok() && insects.depth.has_value() == insects.foot.has_value()) {
    reader.fail(node, "a group of insects has either a depth or a foot");
  }
}

MapInsects readInsectGroup(YamlReader& reader, const YamlNode& node) {
  MapInsects insects;
  if (!reader.expectKeys(
          node, "a group of insects", {InsectKindKey, AtKey, ReachKey, InsectCountKey},
          {InsectSizeKey, InsectDepthKey, InsectFootKey, HoursKey, ColoursKey, RestsKey})) {
    return insects;
  }
  insects.kind = named(reader, reader.field(node, InsectKindKey), InsectKinds);
  insects.at = pair(reader, reader.field(node, AtKey), AtKey);
  insects.reach = pair(reader, reader.field(node, ReachKey), ReachKey);
  if (reader.ok() && (insects.reach.x < 1.0F || insects.reach.y < 1.0F)) {
    reader.fail(node, "reach is how far they fly, 1 or more each way");
  }
  insects.count = positiveInteger(reader, node, InsectCountKey, "{} must be 1 or more");
  if (optionalField(node, InsectSizeKey) != nullptr) {
    insects.size = numberIn(reader, node, InsectSizeKey, 1.0F, InsectSizeRange);
  }
  readInsectDepth(reader, node, insects);
  if (const YamlNode* hours = optionalField(node, HoursKey)) {
    insects.hours = hourList(reader, *hours);
  }
  insects.colours = readChoices(reader, node, ColoursKey, [&reader](const YamlNode& colour) {
    return readColour(reader, colour);
  });
  insects.rests = readChoices(reader, node, RestsKey, [&reader](const YamlNode& rest) {
    return pair(reader, rest, RestsKey);
  });
  return insects;
}

} // namespace

std::vector<MapInsects> readInsects(YamlReader& reader, const YamlNode& list) {
  std::vector<MapInsects> insects;
  std::int32_t count = 0;
  for (const YamlNode& node : reader.sequence(list, InsectsKey)) {
    insects.push_back(readInsectGroup(reader, node));
    count = std::min(count, MaxMapInsects) + std::min(insects.back().count, MaxMapInsects + 1);
  }
  if (reader.ok() && count > MaxMapInsects) {
    reader.fail(list, std::format("more than {} insects", MaxMapInsects));
  }
  return insects;
}

} // namespace dwe::assets::layers
