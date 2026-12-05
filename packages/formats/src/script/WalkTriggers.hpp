#pragma once

#include <ScriptListing.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "script/WalkPaths.hpp"

// What the instructions and tests of a guarded walk say about triggers: which ones an instruction
// writes and which IF tests a path already knows the answer of.
namespace dwe::formats::script::guarded_walk {

inline constexpr std::string_view SetTriggerOp = "set_trigger";
inline constexpr std::string_view UnsetTriggerOp = "unset_trigger";
inline constexpr std::string_view TriggerOperand = "trigger";

// The triggers an instruction makes the path forget: nothing when it writes none the path could
// know (set_trigger and unset_trigger write what the path then knows), an empty list when it may
// write any.
std::optional<std::vector<std::uint16_t>> triggersWrittenBy(const ListingInstruction& instruction);

// The tests of an IF's jump entry: the entries before it that are not jumps.
std::vector<Condition> testsBefore(const ListingInstruction& instruction, std::size_t entry);

// The result of tests that only read triggers the path knows; nothing if one reads anything else.
std::optional<bool> knownResult(const std::vector<Condition>& tests, const PathState& state);

} // namespace dwe::formats::script::guarded_walk
