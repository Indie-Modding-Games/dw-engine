#pragma once

#include <CoreError.hpp>
#include <Ruleset.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The technique specialties a ruleset adds after the base game's (apps/docs/architecture/
// rulesets.md, «Specialties»): the optional `specialties` section. The base game's seven come from
// the battle section's chart and the evolution section's blocks; each added one takes the next
// number, with its name, icon, technique row and chart entries.
namespace dwe::ruleset {

inline constexpr std::string_view SpecialtiesSection = "specialties";

struct AddedSpecialty {
  std::string id;
  // A text key of the packs' localization.
  std::string nameKey;
  // An image of the packs (its path), shown where the base game shows a specialty's icon; empty
  // for none.
  std::string icon;
  // The base specialty whose colour its hit sparks take; none shows no spark, as an unknown one.
  std::optional<std::int32_t> spark;
  // Its technique row, by move id: the block an evolution teaches from and the technique grid's
  // row.
  std::vector<std::string> techniques;
  // The factor (in tenths) of its techniques against each specialty, the base ones first, then the
  // added ones in order.
  std::vector<std::int32_t> attack;
  // The factor of each base specialty's techniques against it.
  std::vector<std::int32_t> defense;
};

struct SpecialtyRules {
  std::vector<AddedSpecialty> added;
  // The whole chart, base and added, replacing the one the battle section and the added entries
  // make (row: the technique's specialty, column: the defender's).
  std::optional<std::vector<std::vector<std::int32_t>>> chart;

  [[nodiscard]] bool empty() const { return added.empty() && !chart; }
};

// Reads the section. The lists' lengths are checked against `baseCount` when it is given.
core::Result<SpecialtyRules> readSpecialtyRules(const Section& section,
                                                std::optional<std::size_t> baseCount = {});

// The ruleset's section, or no added specialty when it has none.
core::Result<SpecialtyRules> readSpecialtyRules(const Ruleset& ruleset,
                                                std::optional<std::size_t> baseCount = {});

// Grows a base chart (square, `base` × `base`) to the base and added specialties, or takes the
// section's whole chart: an error when a list does not fit the sizes.
core::Result<std::vector<std::vector<std::int32_t>>>
specialtyChart(const std::vector<std::vector<std::int32_t>>& base, const SpecialtyRules& rules);

} // namespace dwe::ruleset
