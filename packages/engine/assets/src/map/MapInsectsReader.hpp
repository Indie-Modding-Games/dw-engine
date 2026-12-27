#pragma once

#include <CoreYaml.hpp>
#include <MapInsects.hpp>
#include <YamlReader.hpp>

#include <string_view>
#include <vector>

namespace dwe::assets::layers {

inline constexpr std::string_view InsectsKey = "insects";

std::vector<MapInsects> readInsects(YamlReader& reader, const core::YamlNode& list);

} // namespace dwe::assets::layers
