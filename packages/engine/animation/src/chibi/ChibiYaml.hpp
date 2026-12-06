#pragma once

#include <AnimationChibi.hpp>
#include <CoreYaml.hpp>

#include <optional>
#include <string_view>

namespace dwe::animation::chibi {

// The number a scalar node holds, whole.
[[nodiscard]] std::optional<float> scalarNumber(const core::YamlNode& node);

// The proportion a species' override names (head, torso, neck, arm, leg, hand, foot, tail, wing,
// girth); null for a name it does not know.
[[nodiscard]] float* proportionNamed(ChibiProportions& proportions, std::string_view name);

} // namespace dwe::animation::chibi
