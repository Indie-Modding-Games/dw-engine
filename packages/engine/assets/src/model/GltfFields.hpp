#pragma once

#include <CoreError.hpp>
#include <CoreMath.hpp>
#include <CoreYaml.hpp>
#include <ModelData.hpp>

#include <cgltf.h>

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace dwe::assets {

template <typename T>
std::uint32_t indexIn(const T* item, const T* first) {
  return static_cast<std::uint32_t>(item - first);
}

// The extras of an object as a tree; glTF extras are JSON, which the YAML parser reads too. Empty
// when there are none.
core::Result<std::optional<core::YamlNode>> parseExtras(const cgltf_extras& extras,
                                                        std::string_view owner);

// Reads an optional whole number of an extras mapping in [0, max].
core::Result<std::optional<std::uint32_t>> extrasNumber(const core::YamlNode& extras,
                                                        std::string_view key, std::uint32_t max,
                                                        std::string_view owner);

// Reads an optional VRAM place of an extras mapping, an [x, y] pair.
core::Result<std::optional<VramPoint>> extrasVram(const core::YamlNode& extras,
                                                  std::string_view key, std::string_view owner);

core::Result<bool> extrasFlag(const core::YamlNode& extras, std::string_view key,
                              std::string_view owner);

// Reads every element of an accessor as floats, padded with `fill` up to four components. The
// caller has bounded accessor->count.
core::Result<std::vector<glm::vec4>>
readFloats(const cgltf_accessor* accessor, std::string_view what, glm::vec4 fill = glm::vec4{0.0F});

// Reads every element of an accessor as unsigned integers. The caller has bounded accessor->count.
core::Result<std::vector<std::uint32_t>> readUints(const cgltf_accessor* accessor,
                                                   std::string_view what);

} // namespace dwe::assets
