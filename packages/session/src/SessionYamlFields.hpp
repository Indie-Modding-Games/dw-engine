#pragma once

#include <CoreYaml.hpp>
#include <FieldItemsRules.hpp>
#include <YamlReader.hpp>

#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <string>
#include <string_view>

namespace dwe::session {

// The keys the rules of every talk menu share: the MAPHEAD section of its lines and its lines.
inline constexpr std::string_view LinesSectionKey = "lines_section";
inline constexpr std::string_view LinesKey = "lines";
inline constexpr std::string_view GreetingKey = "greeting";
inline constexpr std::string_view AskKey = "ask";
inline constexpr std::string_view FarewellKey = "farewell";

// The field `key` of `parent`; a negative number fails the reader.
std::int32_t nonNegativeField(assets::YamlReader& reader, const core::YamlNode& parent,
                              std::string_view key);
// The field `key` of `parent`; zero or less fails the reader.
std::int32_t positiveField(assets::YamlReader& reader, const core::YamlNode& parent,
                           std::string_view key);
// The field `key` of `parent`, from 0 to most; a number out of that range fails the reader.
std::int32_t integerInRange(assets::YamlReader& reader, const core::YamlNode& parent,
                            std::string_view key,
                            std::int32_t most = std::numeric_limits<std::int32_t>::max());
// The sound {slot, sound} at `key` of `parent`, each from 0 up; sound keeps its value when the
// mapping is wrong.
template <typename Sound>
void readSound(assets::YamlReader& reader, const core::YamlNode& parent, std::string_view key,
               Sound& sound) {
  const core::YamlNode& node = reader.field(parent, key);
  if (reader.expectKeys(node, key, {"slot", "sound"})) {
    sound = {.slot = integerInRange(reader, node, "slot"),
             .sound = integerInRange(reader, node, "sound")};
  }
}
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
