#pragma once

#include <CoreYaml.hpp>
#include <MapFlows.hpp>
#include <YamlReader.hpp>

#include <string_view>

namespace dwe::assets::layers {

inline constexpr std::string_view FlowsKey = "flows";

MapFlows readFlows(YamlReader& reader, const core::YamlNode& node);

} // namespace dwe::assets::layers
