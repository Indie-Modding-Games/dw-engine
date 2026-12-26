#pragma once

#include <CoreYaml.hpp>
#include <MapJet.hpp>
#include <YamlReader.hpp>

#include <string_view>
#include <vector>

namespace dwe::assets::layers {

inline constexpr std::string_view JetsKey = "jets";

std::vector<MapJet> readJets(YamlReader& reader, const core::YamlNode& list);

} // namespace dwe::assets::layers
