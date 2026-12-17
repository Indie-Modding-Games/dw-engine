#pragma once

#include <CareRules.hpp>
#include <CoreYaml.hpp>
#include <YamlReader.hpp>

#include <string_view>

namespace dwe::game::partner {

// The care section's toilet group.
inline constexpr std::string_view ToiletRulesKey = "toilet";

// Reads the toilet group of the care section; the reader keeps the first problem.
ToiletRules readToiletRules(assets::YamlReader& reader, const core::YamlNode& root);

} // namespace dwe::game::partner
