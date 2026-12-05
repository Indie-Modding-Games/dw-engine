#pragma once

#include <CoreYaml.hpp>
#include <ExeTables.hpp>
#include <TablesYaml.hpp>

#include <yaml/yaml_values.hpp>

#include <concepts>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace dwe::formats::exe {

inline constexpr std::uint8_t NoneU8 = 0xFF;
// The key and document name of data/item_effects
// (packages/content/schemas/item_effects.schema.json).
inline constexpr std::string_view ItemEffectsKey = "item_effects";

// Resolves the references between tables to ids while the documents are built, and collects
// what a reader of the extraction report should know.
class TableReferences {
public:
  explicit TableReferences(const ExecutableTables& tables) : ids_(makeTableIds(tables)) {}

  [[nodiscard]] const TableIds& ids() const { return ids_; }

  // A game text; notes the ones that keep escaped bytes.
  core::YamlNode text(const std::string& raw, std::string_view where);

  // A reference by index: the id, null for the "none" value, or the raw number (with a note) if it
  // is outside the table.
  template <std::integral T>
  core::YamlNode reference(const std::vector<std::string>& ids, T index, std::optional<T> none,
                           std::string_view where) {
    if (none && index == *none) {
      return yaml::null();
    }
    if (std::cmp_greater_equal(index, 0) && std::cmp_less(index, ids.size())) {
      return yaml::quoted(ids[static_cast<std::size_t>(index)]);
    }
    note(std::format("{}: reference {} is outside its table", where, index));
    return yaml::number(index);
  }

  // A Digimon type stored in a signed field (-1 = none) or an unsigned byte (0xFF = none).
  template <std::integral T>
  core::YamlNode digimonRef(T type, std::string_view where) {
    return reference<T>(ids_.digimon, type, static_cast<T>(std::is_signed_v<T> ? -1 : NoneU8),
                        where);
  }

  // The Digimon a record belongs to, by the record's own position.
  core::YamlNode digimonAt(std::size_t type, std::string_view where) {
    return reference<std::size_t>(ids_.digimon, type, std::nullopt, where);
  }

  void note(std::string text) { notes_.push_back(std::move(text)); }
  std::vector<std::string> takeNotes() { return std::move(notes_); }

private:
  TableIds ids_;
  std::vector<std::string> notes_;
};

// The documents, each from its group of tables.
core::YamlNode digimonDocument(const ExecutableTables& tables, TableReferences& refs);
core::YamlNode skeletonsDocument(const ExecutableTables& tables, TableReferences& refs);
core::YamlNode movesDocument(const ExecutableTables& tables, TableReferences& refs);
core::YamlNode itemsDocument(const ExecutableTables& tables, TableReferences& refs);
core::YamlNode itemEffectsDocument(const ExecutableTables& tables, TableReferences& refs);
core::YamlNode cardsDocument(const ExecutableTables& tables, TableReferences& refs);
core::YamlNode shopsDocument(const ExecutableTables& tables, TableReferences& refs);
core::YamlNode evolutionDocument(const ExecutableTables& tables, TableReferences& refs);
core::YamlNode evolutionChartDocument(const ExecutableTables& tables, TableReferences& refs);
core::YamlNode chartDetailDocument(const ExecutableTables& tables);
core::YamlNode raiseDocument(const ExecutableTables& tables, TableReferences& refs);
core::YamlNode tournamentsDocument(const ExecutableTables& tables, TableReferences& refs);
core::YamlNode medalsDocument(const ExecutableTables& tables, TableReferences& refs);
core::YamlNode musicDocument(const ExecutableTables& tables, TableReferences& refs);
core::YamlNode mapsDocument(const ExecutableTables& tables, TableReferences& refs);

} // namespace dwe::formats::exe
