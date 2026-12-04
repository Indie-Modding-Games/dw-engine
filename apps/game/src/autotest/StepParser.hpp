#pragma once

#include <dwe/assets/yaml_reader.hpp>
#include <dwe/core/yaml.hpp>

#include <optional>
#include <string_view>
#include <vector>

#include "autotest/AutotestRoute.hpp"

namespace dwe::app {

// A list of steps, where repeat: {times, steps} stands for its steps that many times over and
// when: {conditions, steps} for a guard followed by its block.
void readAutotestSteps(assets::YamlReader& reader, const core::YamlNode& node,
                       std::vector<AutotestStep>& steps);

[[nodiscard]] std::optional<AutotestDevice> autotestDeviceNamed(std::string_view name);

} // namespace dwe::app
