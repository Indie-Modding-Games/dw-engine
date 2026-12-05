#pragma once

#include <CoreYaml.hpp>
#include <FieldItemsRules.hpp>
#include <YamlReader.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>

namespace dwe::session {

// The field `key` of `parent`; a negative number fails the reader.
std::int32_t nonNegativeField(assets::YamlReader& reader, const core::YamlNode& parent,
                              std::string_view key);
// The field `key` of `parent`; zero or less fails the reader.
std::int32_t positiveField(assets::YamlReader& reader, const core::YamlNode& parent,
                           std::string_view key);
// A shop's fail_sound {slot, sound} and trade_sound {map, slot, sound}: the sound of a trade on
// that map.
struct ShopSounds {
  SoundCue fail;
  std::string tradeMap;
  SoundCue trade;
};
ShopSounds readShopSounds(assets::YamlReader& reader, const core::YamlNode& root);
// A save's item counts: {listKey: [{item, count}]}.
core::YamlNode itemCountsNode(std::string_view listKey,
                              const std::map<std::string, std::int32_t, std::less<>>& counts);

} // namespace dwe::session
