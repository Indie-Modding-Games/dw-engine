#include <dwe/assets/OriginalSpeciesTables.hpp>

#include <algorithm>
#include <charconv>
#include <format>
#include <vector>

#include "species/OriginalKeys.hpp"

namespace dwe::assets {

namespace {

using core::YamlNode;
using namespace original;

YamlNode quotedText(std::string_view text) {
  return YamlNode::scalar(std::string{text}, YamlNode::ScalarStyle::Quoted);
}

YamlNode number(std::int32_t value) {
  return YamlNode::scalar(std::to_string(value));
}

const YamlNode& emptyMapping() {
  static const YamlNode empty = YamlNode::mapping();
  return empty;
}

const YamlNode& blockOf(const YamlNode& file, std::string_view key) {
  const YamlNode* found = file.find(key);
  return found != nullptr && found->isMapping() ? *found : emptyMapping();
}

YamlNode valueOr(const YamlNode& node, std::string_view key) {
  const YamlNode* value = node.find(key);
  return value == nullptr ? null() : *value;
}

// Puts a folder block back as table keys, null where the folder left one out.
template <std::size_t N>
void unblock(YamlNode& row, const YamlNode& block, const std::array<KeyPair, N>& keys) {
  for (const auto& [tableKey, folderKey] : keys) {
    row.set(std::string{tableKey}, valueOr(block, folderKey));
  }
}

YamlNode keyed(std::string_view key, std::string_view id, std::int32_t index) {
  YamlNode row = YamlNode::mapping();
  row.set(std::string{key}, quotedText(id));
  row.set(std::string{IndexKey}, number(index));
  return row;
}

YamlNode movesOf(const YamlNode& species) {
  YamlNode moves = YamlNode::sequence();
  const YamlNode* list = species.find(MovesKey);
  const std::size_t used = list != nullptr && list->isSequence() ? list->items().size() : 0;
  for (std::size_t slot = 0; slot < std::max(MoveSlots, used); ++slot) {
    moves.append(slot < used ? list->items()[slot] : null());
  }
  return moves;
}

YamlNode digimonRow(const OriginalSpecies& species) {
  const YamlNode& file = species.species;
  YamlNode row = YamlNode::mapping();
  row.set(std::string{IdKey}, quotedText(species.id));
  YamlNode original = blockOf(file, OriginalKey);
  original.set(std::string{IndexKey}, number(species.index));
  unblock(row, original, OriginalBlock);
  unblock(row, blockOf(file, SizeKey), SizeBlock);
  row.set("type", valueOr(file, "type"));
  row.set("level", valueOr(file, "level"));
  const YamlNode& battle = blockOf(file, BattleKey);
  unblock(row, battle, BattleBlock);
  row.set(std::string{MovesKey}, movesOf(file));
  if (const YamlNode* fx = battle.find(ConditionFxKey)) {
    row.set(std::string{ConditionFxKey}, *fx);
  }
  return row;
}

YamlNode raiseRow(const OriginalSpecies& species, const YamlNode& care) {
  YamlNode row = keyed(RaiseKey, species.id, species.index);
  unblock(row, care, CareBlock);
  return row;
}

YamlNode requirementRow(const OriginalSpecies& species, const YamlNode& requirement) {
  YamlNode row = keyed(TargetKey, species.id, species.index);
  for (const core::YamlEntry& entry : requirement.entries()) {
    row.set(entry.key, entry.value);
  }
  return row;
}

YamlNode statsRow(const OriginalSpecies& species, const YamlNode& stats) {
  YamlNode row = keyed(TargetKey, species.id, species.index);
  unblock(row, stats, StatsBlock);
  row.set(std::string{TargetDigimonKey}, quotedText(species.id));
  return row;
}

YamlNode pathsRow(const OriginalSpecies& species, const YamlNode& paths) {
  YamlNode row = keyed(PathKey, species.id, species.index);
  row.set("from", valueOr(paths, "from"));
  row.set("to", valueOr(paths, "to"));
  return row;
}

YamlNode chartCell(const OriginalSpecies& species, const YamlNode& cell) {
  YamlNode row = keyed(ChartKey, species.id, species.index);
  unblock(row, cell, CellBlock);
  return row;
}

struct ViewLists {
  YamlNode digimon = YamlNode::sequence();
  YamlNode raise = YamlNode::sequence();
  YamlNode requirements = YamlNode::sequence();
  YamlNode statsGains = YamlNode::sequence();
  YamlNode paths = YamlNode::sequence();
  YamlNode cells = YamlNode::sequence();
  std::string chartImage;
};

void addRows(const OriginalSpecies& species, ViewLists& lists) {
  lists.digimon.append(digimonRow(species));
  if (const YamlNode* care = species.species.find(CareKey)) {
    lists.raise.append(raiseRow(species, *care));
  }
  if (const YamlNode* stats = species.species.find(StatsKey)) {
    lists.statsGains.append(statsRow(species, *stats));
  }
  if (const YamlNode* requirement = species.evolution.find(RequirementKey)) {
    lists.requirements.append(requirementRow(species, *requirement));
  }
  if (const YamlNode* paths = species.evolution.find(PathsKey)) {
    lists.paths.append(pathsRow(species, *paths));
  }
  if (const YamlNode* cell = species.chart.find(CellKey); cell != nullptr && cell->isMapping()) {
    if (const YamlNode* image = cell->find(ImageKey); image && lists.chartImage.empty()) {
      lists.chartImage = image->text();
    }
    lists.cells.append(chartCell(species, *cell));
  }
}

YamlNode tableOf(std::string_view section, YamlNode rows) {
  YamlNode table = YamlNode::mapping();
  table.set(std::string{section}, std::move(rows));
  return table;
}

void addNames(const OriginalSpecies& species, std::map<std::string, YamlNode, std::less<>>& names) {
  for (const auto& [language, name] : species.names) {
    auto [table, added] = names.try_emplace(language, YamlNode::mapping());
    table->second.set(std::format("{}.{}", NamesBlock, species.id), quotedText(name));
  }
}

} // namespace

std::optional<std::int32_t> originalIndexOf(const core::YamlNode& species) {
  const YamlNode* original = species.find(OriginalKey);
  const YamlNode* index = original != nullptr ? original->find(IndexKey) : nullptr;
  if (index == nullptr || !index->isScalar()) {
    return std::nullopt;
  }
  std::int32_t value = 0;
  const std::string& text = index->text();
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size() || value < 0) {
    return std::nullopt;
  }
  return value;
}

core::Result<OriginalTablesView> joinOriginalTables(std::span<const OriginalSpecies> species) {
  std::vector<const OriginalSpecies*> ordered;
  for (const OriginalSpecies& one : species) {
    ordered.push_back(&one);
  }
  std::ranges::sort(ordered, {}, &OriginalSpecies::index);
  const auto twice = std::ranges::adjacent_find(
      ordered, [](const auto* lhs, const auto* rhs) { return lhs->index == rhs->index; });
  if (twice != ordered.end()) {
    return core::fail(std::format("species {} and {} have the same original number {}",
                                  (*twice)->id, (*std::next(twice))->id, (*twice)->index));
  }
  ViewLists lists;
  OriginalTablesView view;
  for (const OriginalSpecies* one : ordered) {
    addRows(*one, lists);
    addNames(*one, view.names);
  }
  view.digimon = tableOf(DigimonSection, std::move(lists.digimon));
  // The rulesets name the care and evolution tables, so they are there even with no rows; the
  // chart needs an image, so it is there only with cells.
  view.raise = tableOf(RaiseSection, std::move(lists.raise));
  view.evolution = tableOf(RequirementsSection, std::move(lists.requirements));
  view.evolution.set(std::string{StatsGainsSection}, std::move(lists.statsGains));
  view.evolution.set(std::string{PathsSection}, std::move(lists.paths));
  if (!lists.cells.items().empty()) {
    view.chart.set(std::string{ImageKey}, quotedText(lists.chartImage));
    view.chart.set(std::string{ChartEntries}, std::move(lists.cells));
  }
  return view;
}

} // namespace dwe::assets
