#pragma once

#include <CoreYaml.hpp>
#include <YamlReader.hpp>

#include <format>
#include <string_view>

namespace dwe::game::weather {

// A number from 0 to 1, failing the read with `what` when it is outside.
inline float readUnit(assets::YamlReader& reader, const core::YamlNode& node,
                      std::string_view what) {
  const float value = reader.number(node);
  if (reader.ok() && (value < 0.0F || value > 1.0F)) {
    reader.fail(node, std::format("{} is from 0 to 1", what));
  }
  return value;
}

} // namespace dwe::game::weather
