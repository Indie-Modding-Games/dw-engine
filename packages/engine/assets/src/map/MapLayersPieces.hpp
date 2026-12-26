#pragma once

#include <CoreYaml.hpp>
#include <MapLayers.hpp>
#include <YamlReader.hpp>

#include <vector>

namespace dwe::assets::layers {

std::vector<MapPiece> readPieces(YamlReader& reader, const core::YamlNode& list);
std::vector<MapPlane> readPlanes(YamlReader& reader, const core::YamlNode& list);
std::vector<MapPoints> readPoints(YamlReader& reader, const core::YamlNode& list);

} // namespace dwe::assets::layers
