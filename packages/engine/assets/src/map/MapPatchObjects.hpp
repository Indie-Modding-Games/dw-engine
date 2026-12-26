#pragma once

#include <CoreYaml.hpp>
#include <YamlReader.hpp>

#include <string_view>

namespace dwe::assets {

inline constexpr std::string_view SpritesKey = "sprites";
inline constexpr std::string_view InstancesKey = "instances";

// The whole sprites and instances a map patch puts after the map's own; null when it has none.
struct MapObjectsToAdd {
  const core::YamlNode* sprites = nullptr;
  const core::YamlNode* instances = nullptr;
};

// A copy of the list under a key, empty when there is none.
[[nodiscard]] core::YamlNode listOf(const core::YamlNode& parent, std::string_view key);

// Puts whole records after those of the list under a key, which keep their places.
void addRecords(core::YamlNode& parent, std::string_view key, const core::YamlNode& added);

// Puts them in the `objects` of a map's data. An added instance counts sprites from the first the
// same patch adds, so it does not depend on what the map or a patch below brings.
void addMapObjects(YamlReader& reader, core::YamlNode& objects, const MapObjectsToAdd& added);

} // namespace dwe::assets
