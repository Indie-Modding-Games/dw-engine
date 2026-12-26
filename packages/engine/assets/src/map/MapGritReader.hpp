#pragma once

#include <CoreYaml.hpp>
#include <MapGrit.hpp>
#include <YamlReader.hpp>

#include <string_view>
#include <vector>

namespace dwe::assets::layers {

inline constexpr std::string_view GritKey = "grit";

std::vector<MapGrit> readGrit(YamlReader& reader, const core::YamlNode& list);

} // namespace dwe::assets::layers
