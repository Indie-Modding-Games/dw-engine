#pragma once

#include <CollectionsCup.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

// Entering a pack's cup at the arena counter (apps/docs/modding/collections.md#entering-a-cup):
// whether the counter takes the partner today, and the base cup whose rivals' strength it borrows.
namespace dwe::game::collections {

enum class CupRefusal : std::uint8_t { None, BaseCup, NoRink, NotToday, NoPartner, NotAdmitted };

struct CupEntryFacts {
  std::int32_t cycleDay = 0;
  std::span<const std::vector<std::int32_t>> schedule;
  std::optional<CupEntrant> partner;
  // Whether the game runs curling cups.
  bool rink = false;
};

[[nodiscard]] CupRefusal entryRefusal(const CupDefinition& cup, const CupEntryFacts& facts);
// The text key of the receptionist's line; empty for None.
[[nodiscard]] std::string_view refusalKey(CupRefusal refusal);
// The base cup whose rivals' stats and wins needed a pack's cup takes: the first base cup of its
// grade, else the first base cup; a base cup is its own.
[[nodiscard]] std::int32_t strengthCupOf(std::span<const CupDefinition> cups,
                                         const CupDefinition& cup);

} // namespace dwe::game::collections
