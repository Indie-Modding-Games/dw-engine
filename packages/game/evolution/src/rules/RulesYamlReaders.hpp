#pragma once

#include <CoreYaml.hpp>
#include <EvolutionMessages.hpp>
#include <YamlReader.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::game::evolution {

using assets::YamlReader;
using core::YamlNode;

inline std::int32_t readNumber(YamlReader& reader, const YamlNode& node, std::string_view key) {
  return reader.integer<std::int32_t>(reader.field(node, key));
}

// A divisor or a limit: 0 would divide by zero or never roll.
inline std::int32_t readPositive(YamlReader& reader, const YamlNode& node, std::string_view key) {
  return assets::positiveInteger(reader, node, key, messages::NotPositive);
}

// An optional flag: false when the key is missing.
inline bool readFlag(YamlReader& reader, const YamlNode& node, std::string_view key) {
  const YamlNode* flag = node.find(key);
  return flag != nullptr && reader.boolean(*flag);
}

inline std::vector<std::string> readIds(YamlReader& reader, const YamlNode& node,
                                        std::string_view what) {
  std::vector<std::string> ids;
  for (const YamlNode& item : reader.sequence(node, what)) {
    ids.push_back(reader.text(item));
  }
  return ids;
}

inline std::map<std::string, std::string, std::less<>>
readIdMap(YamlReader& reader, const YamlNode& node, std::string_view what) {
  std::map<std::string, std::string, std::less<>> ids;
  if (!node.isMapping()) {
    reader.fail(node, messages::formatMessage(messages::NotMapping, what));
    return ids;
  }
  for (const core::YamlEntry& entry : node.entries()) {
    ids.insert_or_assign(entry.key, reader.text(entry.value));
  }
  return ids;
}

} // namespace dwe::game::evolution
