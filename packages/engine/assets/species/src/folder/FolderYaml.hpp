#pragma once

#include <SpeciesDefinition.hpp>
#include <dwe/core/error.hpp>

#include <string_view>
#include <vector>

namespace dwe::species {

// The readers of each file of a species folder. `file` names the file in the errors.
core::Result<SpeciesDefinition> parseSpeciesYaml(std::string_view text, std::string_view file);
core::Result<SpeciesText> parseTextYaml(std::string_view text, std::string_view file);
// The edges into it (`from:`) and out of it (`to:`), with the owner as their other end.
core::Result<std::vector<SpeciesEdge>> parseEdgesYaml(std::string_view text, const SpeciesId& owner,
                                                      std::string_view file);
core::Result<ChartHint> parseChartYaml(std::string_view text, std::string_view file);

} // namespace dwe::species
