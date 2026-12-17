#pragma once

#include <CareRules.hpp>
#include <CoreYaml.hpp>
#include <YamlReader.hpp>

#include <string_view>

namespace dwe::game::partner {

// The care section's sleep group.
inline constexpr std::string_view SleepRulesKey = "sleep";

// Reads the sleep group of the care section; the reader keeps the first problem.
SleepRules readSleepRules(assets::YamlReader& reader, const core::YamlNode& root);

} // namespace dwe::game::partner
