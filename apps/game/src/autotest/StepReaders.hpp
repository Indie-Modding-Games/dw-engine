#pragma once

#include <dwe/assets/yaml_reader.hpp>
#include <dwe/core/yaml.hpp>

#include "autotest/AutotestRoute.hpp"

namespace dwe::app {

// Reads a step's value, the step's kind already set: what each kind takes and the timeout it
// starts with.
void readStepValue(assets::YamlReader& reader, const core::YamlNode& value, AutotestStep& step);

// Reads the conditions of a wait, a script_if or a when.
void readStepCondition(assets::YamlReader& reader, const core::YamlNode& node, AutotestStep& step);

} // namespace dwe::app
