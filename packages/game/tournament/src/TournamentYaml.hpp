#pragma once

#include <CoreYaml.hpp>
#include <YamlReader.hpp>

#include <cstdint>
#include <string_view>
#include <vector>

namespace dwe::game::tournament {

// A sequence of whole numbers; none (and an error) when the node is not one.
inline std::vector<std::int32_t> readIntegers(assets::YamlReader& reader,
                                              const core::YamlNode& node, std::string_view what) {
  std::vector<std::int32_t> values;
  for (const core::YamlNode& value : reader.sequence(node, what)) {
    values.push_back(reader.integer<std::int32_t>(value));
  }
  return values;
}

} // namespace dwe::game::tournament
