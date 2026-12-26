#pragma once

#include <AssetsAmbience.hpp>
#include <CoreYaml.hpp>
#include <YamlReader.hpp>

#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <vector>

// The readers the ambience's yaml files share.
namespace dwe::assets {

inline std::string textOr(YamlReader& reader, const core::YamlNode& mapping, std::string_view key) {
  const core::YamlNode* node = mapping.find(key);
  return node != nullptr ? reader.text(*node) : std::string{};
}

// A number from 0 to 1.
inline float gainOr(YamlReader& reader, const core::YamlNode& mapping, std::string_view key,
                    float fallback) {
  const core::YamlNode* node = mapping.find(key);
  if (node == nullptr) {
    return fallback;
  }
  const float gain = reader.number(*node);
  if (reader.ok() && !(gain >= 0.0F && gain <= 1.0F)) {
    reader.fail(*node, std::format("{} goes from 0 to 1", key));
  }
  return gain;
}

inline float positiveOr(YamlReader& reader, const core::YamlNode& mapping, std::string_view key,
                        float fallback) {
  const core::YamlNode* node = mapping.find(key);
  if (node == nullptr) {
    return fallback;
  }
  const float value = reader.number(*node);
  if (reader.ok() && !(value > 0.0F)) {
    reader.fail(*node, std::format("{} is more than 0", key));
  }
  return value;
}

inline std::vector<std::string> textsOf(YamlReader& reader, const core::YamlNode& mapping,
                                        std::string_view key) {
  std::vector<std::string> texts;
  if (const core::YamlNode* node = mapping.find(key)) {
    for (const core::YamlNode& item : reader.sequence(*node, key)) {
      texts.push_back(reader.text(item));
    }
  }
  return texts;
}

inline AmbienceHours hoursOf(YamlReader& reader, const core::YamlNode& node) {
  AmbienceHours hours{};
  for (const core::YamlNode& item : reader.sequence(node, "hours")) {
    const std::string name = reader.text(item);
    if (const auto hour = ambienceHourNamed(name)) {
      hours[static_cast<std::size_t>(*hour)] = true;
    } else if (reader.ok()) {
      reader.fail(item, std::format("an hour is day, dusk or night, not '{}'", name));
    }
  }
  return hours;
}

} // namespace dwe::assets
