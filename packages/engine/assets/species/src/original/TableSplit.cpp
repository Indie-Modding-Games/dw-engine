#include <OriginalTables.hpp>
#include <SpeciesDefinition.hpp>

#include <format>
#include <span>
#include <string_view>

#include "original/OriginalKeys.hpp"

namespace dwe::species {

namespace {

using core::YamlNode;
using namespace original;

// The rows of a section by the species they belong to.
using RowsBySpecies = std::map<std::string, const YamlNode*, std::less<>>;

RowsBySpecies rowsOf(const std::optional<YamlNode>& table, std::string_view section,
                     std::string_view key) {
  RowsBySpecies rows;
  const YamlNode* list = table ? table->find(section) : nullptr;
  if (list == nullptr || !list->isSequence()) {
    return rows;
  }
  for (const YamlNode& row : list->items()) {
    if (const YamlNode* id = row.isMapping() ? row.find(key) : nullptr; id && id->isScalar()) {
      rows.emplace(id->text(), &row);
    }
  }
  return rows;
}

template <std::size_t N>
YamlNode block(const YamlNode& row, const std::array<KeyPair, N>& keys) {
  YamlNode out = YamlNode::mapping();
  for (const auto& [tableKey, folderKey] : keys) {
    if (const YamlNode* value = row.find(tableKey); value != nullptr && !isNull(*value)) {
      out.set(std::string{folderKey}, *value);
    }
  }
  return out;
}

YamlNode movesOf(const YamlNode& row) {
  YamlNode moves = YamlNode::sequence();
  const YamlNode* list = row.find(MovesKey);
  if (list == nullptr || !list->isSequence()) {
    return moves;
  }
  std::size_t used = list->items().size();
  while (used > 0 && isNull(list->items()[used - 1])) {
    --used;
  }
  for (const YamlNode& move : list->items().first(used)) {
    moves.append(move);
  }
  return moves;
}

YamlNode battleOf(const YamlNode& row) {
  YamlNode battle = YamlNode::mapping();
  for (const auto& [tableKey, folderKey] : BattleBlock) {
    if (const YamlNode* value = row.find(tableKey)) {
      battle.set(std::string{folderKey}, *value);
    }
  }
  if (const YamlNode* fx = row.find(ConditionFxKey)) {
    battle.set(std::string{ConditionFxKey}, *fx);
  }
  return battle;
}

YamlNode copyOf(const YamlNode& row, std::string_view key) {
  const YamlNode* value = row.find(key);
  return value == nullptr ? null() : *value;
}

// species.yaml of a species: its row of data/digimon, its care and its reference stats.
YamlNode speciesFile(const YamlNode& row, const YamlNode* care, const YamlNode* stats) {
  YamlNode file = YamlNode::mapping();
  file.set(std::string{FormatKey}, YamlNode::scalar(std::to_string(SpeciesFormat)));
  file.set(std::string{IdKey}, copyOf(row, IdKey));
  file.set(std::string{OriginalKey}, block(row, OriginalBlock));
  file.set("level", copyOf(row, "level"));
  file.set("type", copyOf(row, "type"));
  file.set(std::string{SizeKey}, block(row, SizeBlock));
  if (YamlNode moves = movesOf(row); !moves.items().empty()) {
    file.set(std::string{MovesKey}, std::move(moves));
  }
  file.set(std::string{BattleKey}, battleOf(row));
  if (stats != nullptr) {
    file.set(std::string{StatsKey}, block(*stats, StatsBlock));
  }
  if (care != nullptr) {
    file.set(std::string{CareKey}, block(*care, CareBlock));
  }
  return file;
}

// The requirement row without the keys that name its species.
YamlNode requirementOf(const YamlNode& row) {
  YamlNode out = YamlNode::mapping();
  for (const core::YamlEntry& entry : row.entries()) {
    if (entry.key != TargetKey && entry.key != IndexKey) {
      out.set(entry.key, entry.value);
    }
  }
  return out;
}

YamlNode pathsOf(const YamlNode& row) {
  YamlNode out = YamlNode::mapping();
  out.set("from", copyOf(row, "from"));
  out.set("to", copyOf(row, "to"));
  return out;
}

const YamlNode* rowOf(const RowsBySpecies& rows, std::string_view id) {
  const auto found = rows.find(id);
  return found == rows.end() ? nullptr : found->second;
}

struct SplitTables {
  RowsBySpecies raise;
  RowsBySpecies requirements;
  RowsBySpecies statsGains;
  RowsBySpecies paths;
  RowsBySpecies cells;
  std::string chartImage;
};

void addEvolution(const SplitTables& tables, std::string_view id, const std::string& folder,
                  FolderDocuments& files) {
  YamlNode evolution = YamlNode::mapping();
  if (const YamlNode* requirement = rowOf(tables.requirements, id)) {
    evolution.set(std::string{RequirementKey}, requirementOf(*requirement));
  }
  if (const YamlNode* paths = rowOf(tables.paths, id)) {
    evolution.set(std::string{PathsKey}, pathsOf(*paths));
  }
  if (!evolution.entries().empty()) {
    files.emplace(std::format("{}/evolution.yaml", folder), std::move(evolution));
  }
}

void addChart(const SplitTables& tables, std::string_view id, const std::string& folder,
              FolderDocuments& files) {
  const YamlNode* entry = rowOf(tables.cells, id);
  if (entry == nullptr) {
    return;
  }
  YamlNode cell = YamlNode::mapping();
  cell.set(std::string{ImageKey},
           YamlNode::scalar(tables.chartImage, YamlNode::ScalarStyle::Quoted));
  for (const core::YamlEntry& value : block(*entry, CellBlock).entries()) {
    cell.set(value.key, value.value);
  }
  YamlNode chart = YamlNode::mapping();
  chart.set(std::string{CellKey}, std::move(cell));
  files.emplace(std::format("{}/chart.yaml", folder), std::move(chart));
}

void addName(const OriginalTableDocuments& documents, const YamlNode& row,
             const std::string& folder, FolderDocuments& files) {
  const YamlNode* index = row.find(IndexKey);
  const std::size_t slot =
      index == nullptr ? documents.englishNames.size() : std::stoul(index->text());
  if (slot >= documents.englishNames.size() || documents.englishNames[slot].empty()) {
    return;
  }
  YamlNode text = YamlNode::mapping();
  text.set(std::string{NameKey},
           YamlNode::scalar(documents.englishNames[slot], YamlNode::ScalarStyle::Quoted));
  files.emplace(std::format("{}/text/en.yaml", folder), std::move(text));
}

SplitTables splitTablesOf(const OriginalTableDocuments& documents) {
  SplitTables tables{
      .raise = rowsOf(documents.raise, RaiseSection, RaiseKey),
      .requirements = rowsOf(documents.evolution, RequirementsSection, TargetKey),
      .statsGains = rowsOf(documents.evolution, StatsGainsSection, TargetKey),
      .paths = rowsOf(documents.evolution, PathsSection, PathKey),
      .cells = rowsOf(documents.chart, ChartEntries, ChartKey),
      .chartImage = {},
  };
  if (const YamlNode* image = documents.chart ? documents.chart->find(ImageKey) : nullptr) {
    tables.chartImage = image->text();
  }
  return tables;
}

} // namespace

core::Result<FolderDocuments> splitOriginalTables(const OriginalTableDocuments& documents) {
  const YamlNode* rows = documents.digimon.find(DigimonSection);
  if (rows == nullptr || !rows->isSequence()) {
    return core::fail("data/digimon: no digimon list");
  }
  const SplitTables tables = splitTablesOf(documents);
  FolderDocuments files;
  for (const YamlNode& row : rows->items()) {
    const YamlNode* id = row.isMapping() ? row.find(IdKey) : nullptr;
    if (id == nullptr || !id->isScalar() || row.find(IndexKey) == nullptr) {
      return core::fail("data/digimon: a row without id or index");
    }
    const std::string folder = std::format("digimon/{}", id->text());
    files.emplace(
        std::format("{}/species.yaml", folder),
        speciesFile(row, rowOf(tables.raise, id->text()), rowOf(tables.statsGains, id->text())));
    addEvolution(tables, id->text(), folder, files);
    addChart(tables, id->text(), folder, files);
    addName(documents, row, folder, files);
  }
  return files;
}

} // namespace dwe::species
