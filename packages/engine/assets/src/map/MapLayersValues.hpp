#pragma once

#include <CoreYaml.hpp>
#include <MapLayers.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <utility>

// Values several parts of a layers.yaml have.
namespace dwe::assets::layers {

inline constexpr std::string_view PictureKey = "picture";
inline constexpr std::string_view PhaseKey = "phase";
inline constexpr std::string_view SpeedKey = "speed";
inline constexpr std::string_view HoursKey = "hours";
inline constexpr std::string_view TriggerKey = "trigger";
inline constexpr std::string_view ObjectKey = "object";
inline constexpr std::string_view UnlessKey = "unless";
inline constexpr std::string_view AfterKey = "after";
inline constexpr std::string_view BeforeKey = "before";

// The value at a key a mapping may leave out.
const core::YamlNode* optionalField(const core::YamlNode& mapping, std::string_view key);

// A number from low to high at a key that may be left out.
float numberIn(YamlReader& reader, const core::YamlNode& mapping, std::string_view key,
               float fallback, glm::vec2 range);

// The number of a trigger of the story, at a key that may be left out.
std::optional<std::int32_t> triggerOf(YamlReader& reader, const core::YamlNode& mapping,
                                      std::string_view key = TriggerKey);

// The sprites something goes with, at two keys that may be left out; `what` it is, for the error.
MapTie tieOf(YamlReader& reader, const core::YamlNode& mapping, std::string_view what);

// Two numbers, `[x, y]`.
glm::vec2 pair(YamlReader& reader, const core::YamlNode& node, std::string_view what);

// `[x, y, width, height]`, not empty.
void readBox(YamlReader& reader, const core::YamlNode& mapping, glm::vec2& position,
             glm::vec2& size);

// The name of a picture of the map's layers folder.
std::string pictureName(YamlReader& reader, const core::YamlNode& node);

// One picture, or one per hour with the day's.
MapHourNames hourNames(YamlReader& reader, const core::YamlNode& mapping,
                       std::string_view key = PictureKey);

// A number per hour from 0 to `high`: 0 for the hours left out, `fallback` with no key at all.
PerHour<float> hourNumbers(YamlReader& reader, const core::YamlNode& mapping, std::string_view key,
                           float fallback, float high);

// The hours of a list of their names.
PerHour<bool> hourList(YamlReader& reader, const core::YamlNode& node);

// The value a name stands for in a table of them, or the first (and an error).
template <typename T, std::size_t N>
T named(YamlReader& reader, const core::YamlNode& node,
        const std::array<std::pair<std::string_view, T>, N>& names) {
  const std::string name = reader.text(node);
  const auto found = std::ranges::find(names, name, &std::pair<std::string_view, T>::first);
  if (found == names.end()) {
    std::string known;
    for (const auto& entry : names) {
      known += (known.empty() ? "" : ", ") + std::string{entry.first};
    }
    reader.fail(node, "'" + name + "' is not one of " + known);
    return names.front().second;
  }
  return found->second;
}

} // namespace dwe::assets::layers
