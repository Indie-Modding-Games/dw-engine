#pragma once

#include <dwe/assets/digimon_table.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::species {

class SpeciesCatalog;

// The disc's species numbers (0-179) and the ids they belong to: the only place that knows them
// (D10). Only the compatibility layer of the original's scripts asks it; the rest of the game names
// species by id. Built from the `original.index` of the disc species' folders.
class OriginalIndex {
public:
  OriginalIndex() = default;
  explicit OriginalIndex(const SpeciesCatalog& catalog);
  // From the species table's view of the disc species (their rows keep their number).
  explicit OriginalIndex(const assets::DigimonTable& table);

  // Adds a species; false when its number or id is already taken.
  bool add(std::int32_t number, std::string id);

  [[nodiscard]] std::optional<std::string_view> idOf(std::int64_t number) const;
  [[nodiscard]] std::optional<std::int32_t> numberOf(std::string_view id) const;
  [[nodiscard]] std::size_t size() const { return ids_.size(); }

private:
  std::map<std::int32_t, std::string> ids_;
  std::map<std::string, std::int32_t, std::less<>> numbers_;
};

} // namespace dwe::species
