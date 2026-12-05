#pragma once

#include <CoreYaml.hpp>
#include <EvolutionRules.hpp>
#include <YamlReader.hpp>

#include <optional>

namespace dwe::game::evolution {

// The evolution scene section of the rules; none when the section is absent.
[[nodiscard]] std::optional<EvolutionSceneRules> readScene(assets::YamlReader& reader,
                                                           const core::YamlNode* node);

} // namespace dwe::game::evolution
