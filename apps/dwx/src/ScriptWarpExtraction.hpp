#pragma once

#include <AssetId.hpp>
#include <CoreError.hpp>
#include <CoreYaml.hpp>

#include <cstddef>
#include <cstdint>
#include <map>
#include <span>

#include "extractor.hpp"

namespace dwe::dwx {

// A YAML document as an output file of an extraction.
[[nodiscard]] core::Result<OutputFile> yamlOutput(const core::Result<assets::AssetId>& id,
                                                  const core::YamlNode& node);

// The map changes of every map's scripts (formats::script::findScriptWarps): field/script_warps,
// and the triggers a new game sets: data/new_game_story. `scripts` holds every script of the pack,
// MAPHEAD as script 0; one that does not structure is noted and left out. Without the executable's
// tables the maps have no ids, and nothing is written.
[[nodiscard]] core::Result<void>
addScriptWarps(Extraction& extraction, const Disc& disc,
               const std::map<std::uint16_t, std::span<const std::byte>>& scripts);

} // namespace dwe::dwx
