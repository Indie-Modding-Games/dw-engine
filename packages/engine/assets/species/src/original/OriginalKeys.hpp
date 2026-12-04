#pragma once

#include <dwe/core/yaml.hpp>

#include <array>
#include <cstddef>
#include <string_view>
#include <utility>

// The keys of the disc's tables and where each one goes in a species folder: the split (dwx) and
// the join (the catalog's view) both read them from here, so one is the other's inverse.
namespace dwe::species::original {

inline constexpr std::string_view IdKey = "id";
inline constexpr std::string_view IndexKey = "index";
inline constexpr std::string_view FormatKey = "format";
inline constexpr std::string_view OriginalKey = "original";
inline constexpr std::string_view SizeKey = "size";
inline constexpr std::string_view BattleKey = "battle";
inline constexpr std::string_view MovesKey = "moves";
inline constexpr std::string_view StatsKey = "stats";
inline constexpr std::string_view CareKey = "care";
inline constexpr std::string_view RequirementKey = "requirement";
inline constexpr std::string_view PathsKey = "paths";
inline constexpr std::string_view CellKey = "cell";
inline constexpr std::string_view ImageKey = "image";
inline constexpr std::string_view NameKey = "name";
inline constexpr std::string_view NamesBlock = "digimon_names";

// Tables and their sections.
inline constexpr std::string_view DigimonSection = "digimon";
inline constexpr std::string_view RaiseSection = "raise";
inline constexpr std::string_view RequirementsSection = "requirements";
inline constexpr std::string_view StatsGainsSection = "stats_gains";
inline constexpr std::string_view PathsSection = "paths";
inline constexpr std::string_view ChartEntries = "entries";
inline constexpr std::string_view RaiseKey = "digimon";
inline constexpr std::string_view TargetKey = "target";
inline constexpr std::string_view TargetDigimonKey = "target_digimon";
inline constexpr std::string_view PathKey = "digimon";
inline constexpr std::string_view ChartKey = "digimon";

// A table key and the key it has in its block of the folder.
using KeyPair = std::pair<std::string_view, std::string_view>;

// data/digimon row -> species.yaml blocks, in the row's order.
inline constexpr std::array<KeyPair, 4> OriginalBlock{{{"index", "index"},
                                                       {"name", "name"},
                                                       {"file_name", "file_name"},
                                                       {"bone_count", "bone_count"}}};
inline constexpr std::array<KeyPair, 2> SizeBlock{{{"radius", "radius"}, {"height", "height"}}};
inline constexpr std::array<KeyPair, 3> BattleBlock{
    {{"special", "special"}, {"drop_item", "drop_item"}, {"drop_chance", "drop_chance"}}};
// After the moves in the row, in `battle` in the folder; a species of no battle has none.
inline constexpr std::string_view ConditionFxKey = "condition_fx";
inline constexpr std::array<KeyPair, 6> StatsBlock{{{"hp", "hp"},
                                                    {"mp", "mp"},
                                                    {"offense", "offense"},
                                                    {"defense", "defense"},
                                                    {"speed", "speed"},
                                                    {"brains", "brains"}}};
// data/raise row -> species.yaml `care`.
inline constexpr std::array<KeyPair, 13> CareBlock{{{"hunger_times", "hunger_hours"},
                                                    {"energy_cap", "energy_cap"},
                                                    {"energy_threshold", "energy_threshold"},
                                                    {"energy_usage", "energy_usage"},
                                                    {"poop_timer", "poop_timer"},
                                                    {"unknown_0e", "unknown_0e"},
                                                    {"poop_size", "poop_size"},
                                                    {"favorite_food", "favorite_food"},
                                                    {"sleep_cycle", "sleep_cycle"},
                                                    {"favored_region", "favored_region"},
                                                    {"training_type", "training_type"},
                                                    {"default_weight", "weight"},
                                                    {"view", "view"}}};
inline constexpr std::array<KeyPair, 5> CellBlock{
    {{"x", "x"}, {"y", "y"}, {"u", "u"}, {"v", "v"}, {"palette", "palette"}}};

inline constexpr std::size_t MoveSlots = 16;

inline bool isNull(const core::YamlNode& node) {
  return node.isScalar() && node.style() == core::YamlNode::ScalarStyle::Plain &&
         (node.text() == "null" || node.text() == "~" || node.text().empty());
}

inline core::YamlNode null() {
  return core::YamlNode::scalar("null");
}

} // namespace dwe::species::original
