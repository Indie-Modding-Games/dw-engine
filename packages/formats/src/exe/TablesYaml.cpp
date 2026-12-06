#include <TablesYaml.hpp>

#include <yaml/yaml_values.hpp>

#include <algorithm>
#include <concepts>
#include <format>
#include <iterator>
#include <optional>
#include <set>
#include <type_traits>
#include <utility>

#include "exe/TableReferences.hpp"
#include "messages.hpp"

namespace dwe::formats::exe {

std::string escapeGameText(std::string_view raw) {
  std::string escaped;
  escaped.reserve(raw.size());
  for (const char c : raw) {
    const auto byte = static_cast<unsigned char>(c);
    if (c == '\\') {
      escaped += "\\\\";
    } else if (byte >= 0x20 && byte < 0x7F) {
      escaped += c;
    } else {
      escaped += std::format("\\x{:02X}", byte);
    }
  }
  return escaped;
}

namespace {

// Lowercase ASCII letters and digits of a name, any other run of bytes as one '_'.
std::string idOfName(std::string_view name) {
  std::string id;
  bool pendingSeparator = false;
  for (const char c : name) {
    const bool upper = c >= 'A' && c <= 'Z';
    if (!upper && !(c >= 'a' && c <= 'z') && !(c >= '0' && c <= '9')) {
      pendingSeparator = true;
      continue;
    }
    if (pendingSeparator && !id.empty()) {
      id += '_';
    }
    pendingSeparator = false;
    id += upper ? static_cast<char>(c - 'A' + 'a') : c;
  }
  return id;
}

} // namespace

std::vector<std::string> makeIds(std::span<const std::string> names, std::string_view prefix) {
  std::vector<std::string> ids;
  ids.reserve(names.size());
  std::set<std::string, std::less<>> used;
  for (std::size_t i = 0; i < names.size(); ++i) {
    std::string id = idOfName(names[i]);
    if (id.empty()) {
      id = std::format("{}_{}", prefix, i);
    }
    while (used.contains(id)) {
      id = std::format("{}_{}", id, i);
    }
    used.insert(id);
    ids.push_back(std::move(id));
  }
  return ids;
}

TableIds makeTableIds(const ExecutableTables& tables) {
  std::vector<std::string> digimonNames = tables.digimonFileNames;
  digimonNames.resize(tables.digimonData.size());
  std::vector<std::string> mapNames;
  mapNames.reserve(tables.mapEntries.size());
  std::ranges::transform(tables.mapEntries, std::back_inserter(mapNames),
                         [](const MapEntry& entry) { return entry.filename; });
  std::vector<std::string> itemNames;
  itemNames.reserve(tables.itemPara.size());
  std::ranges::transform(tables.itemPara, std::back_inserter(itemNames),
                         [](const Item& item) { return item.name; });
  std::vector<std::string> moveNames = tables.moveNames;
  moveNames.resize(tables.moveData.size());
  return TableIds{
      .digimon = makeIds(digimonNames, "digimon"),
      .moves = makeIds(moveNames, "move"),
      .items = makeIds(itemNames, "item"),
      .maps = makeIds(mapNames, "map"),
      .tournaments = makeIds(tables.tournamentNames, "tournament"),
      .medals = makeIds(tables.medalNames, "medal"),
      .bgmTracks = makeIds(tables.bgmTrackNames, "bgm"),
  };
}

TablesYaml tablesToYaml(const ExecutableTables& tables) {
  TableReferences refs{tables};
  TablesYaml out;
  const auto add = [&out](std::string_view name, core::YamlNode document) {
    out.documents.push_back({.name = std::string{name}, .document = std::move(document)});
  };
  add("digimon", digimonDocument(tables, refs));
  add("skeletons", skeletonsDocument(tables, refs));
  add("moves", movesDocument(tables, refs));
  add("items", itemsDocument(tables, refs));
  add(ItemEffectsKey, itemEffectsDocument(tables, refs));
  add("evolution", evolutionDocument(tables, refs));
  add("raise", raiseDocument(tables, refs));
  if (!tables.evolutionChart.empty()) {
    add("evolution_chart", evolutionChartDocument(tables, refs));
  }
  if (tables.evolutionChartDetail) {
    add("evolution_chart_detail", chartDetailDocument(tables));
  }
  add("cards", cardsDocument(tables, refs));
  add("tournaments", tournamentsDocument(tables, refs));
  add("medals", medalsDocument(tables, refs));
  add("music", musicDocument(tables, refs));
  add("shops", shopsDocument(tables, refs));
  add("maps", mapsDocument(tables, refs));
  out.notes = refs.takeNotes();
  return out;
}

core::YamlNode TableReferences::text(const std::string& raw, std::string_view where) {
  std::string escaped = escapeGameText(raw);
  if (escaped != raw) {
    note(std::format("{}: text kept with escaped bytes", where));
  }
  return yaml::quoted(std::move(escaped));
}

} // namespace dwe::formats::exe
