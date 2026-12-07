#pragma once

#include <CoreYaml.hpp>
#include <SpeciesSounds.hpp>
#include <YamlReader.hpp>

namespace dwe::species {

// species.yaml `sounds`: `like` (a base species) and a file for any of the sound keys.
SpeciesSounds readSpeciesSounds(assets::YamlReader& reader, const core::YamlNode& node);

} // namespace dwe::species
