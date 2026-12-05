#pragma once

#include <CoreYaml.hpp>
#include <EvolutionMessages.hpp>
#include <YamlReader.hpp>

#include <cstdint>
#include <string_view>

namespace dwe::game::evolution {

using assets::YamlReader;
using core::YamlNode;

inline std::int32_t readNumber(YamlReader& reader, const YamlNode& node, std::string_view key) {
  return reader.integer<std::int32_t>(reader.field(node, key));
}

// A divisor or a limit: 0 would divide by zero or never roll.
inline std::int32_t readPositive(YamlReader& reader, const YamlNode& node, std::string_view key) {
  const YamlNode& value = reader.field(node, key);
  const auto number = reader.integer<std::int32_t>(value);
  if (reader.ok() && number < 1) {
    reader.fail(value, messages::formatMessage(messages::NotPositive, key));
  }
  return number;
}

} // namespace dwe::game::evolution
