#pragma once

#include <CoreError.hpp>
#include <CoreYaml.hpp>
#include <MapDocument.hpp>

namespace dwe::assets {

class YamlReader;

// Reads a map's data from its parsed tree: parseMapDocument without the parsing, so a patch can
// change the tree first (map_patch.hpp).
core::Result<MapDocument> readMapDocument(const core::YamlNode& root);

// Reads an {x, y, z} mapping of whole numbers.
glm::ivec3 readMapVector(YamlReader& reader, const core::YamlNode& node);

// Reads a collision grid in the form of the data's `collision`.
MapCollision readMapCollision(YamlReader& reader, const core::YamlNode& node);

} // namespace dwe::assets
