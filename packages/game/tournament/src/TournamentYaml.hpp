#pragma once

#include <CoreYaml.hpp>
#include <YamlReader.hpp>

#include <cstdint>
#include <string_view>
#include <vector>

namespace dwe::game::tournament {

// The stadium file and the keys more than one of the tournament's readers looks up.
inline constexpr std::string_view StadiumText = "data/stadium";
inline constexpr std::string_view ScheduleKey = "schedule";
inline constexpr std::string_view ArenaKey = "arena";
inline constexpr std::string_view BracketKey = "bracket";
inline constexpr std::string_view ExtraPrizesKey = "extra_prizes";
inline constexpr std::string_view MedalKey = "medal";
inline constexpr std::string_view MusicKey = "music";

// The whole number under `key`.
inline std::int32_t integer(assets::YamlReader& reader, const core::YamlNode& parent,
                            std::string_view key) {
  return reader.integer<std::int32_t>(reader.field(parent, key));
}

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
