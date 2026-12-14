#pragma once

#include <CollectionsCup.hpp>

#include <cstdint>
#include <functional>
#include <span>
#include <string_view>
#include <vector>

// The arena's cup list (apps/docs/modding/collections.md#cup-list): every cup once, with its won
// star, whether it is held today or tomorrow and whether the partner may enter.
namespace dwe::game::collections {

enum class CupFilter : std::uint8_t { All, Today, NotWon, Added, Curling };
inline constexpr std::size_t CupFilterCount = 5;

struct CupListFacts {
  std::int32_t cycleDay = 0;
  std::int32_t cycleDays = 1;
  // The table's schedule: the cups held on each day of the cycle, by index.
  std::span<const std::vector<std::int32_t>> schedule;
  std::function<bool(const CupDefinition&)> won;
  std::function<bool(const CupDefinition&)> admits;
};

struct CupListRow {
  const CupDefinition* cup = nullptr;
  bool won = false;
  bool today = false;
  bool tomorrow = false;
  bool admitsPartner = false;
};

// Whether a cup is held on a day of the cycle: on the table's schedule or among its own days.
[[nodiscard]] bool heldOn(const CupDefinition& cup,
                          std::span<const std::vector<std::int32_t>> schedule, std::int32_t day);

[[nodiscard]] std::vector<CupListRow> listCups(std::span<const CupDefinition> cups,
                                               const CupListFacts& facts, CupFilter filter);

[[nodiscard]] std::string_view filterName(CupFilter filter);
// The filter after this one, back to All after the last.
[[nodiscard]] CupFilter nextFilter(CupFilter filter);

} // namespace dwe::game::collections
