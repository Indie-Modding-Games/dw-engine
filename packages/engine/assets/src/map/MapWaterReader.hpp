#pragma once

#include <CoreYaml.hpp>
#include <MapWater.hpp>
#include <YamlReader.hpp>

namespace dwe::assets::layers {

inline constexpr std::string_view WaterKey = "water";

MapWater readWater(YamlReader& reader, const core::YamlNode& node);

} // namespace dwe::assets::layers
