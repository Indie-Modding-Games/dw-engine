#pragma once

#include <ScriptWarps.hpp>

#include <cstdint>
#include <optional>
#include <string_view>

// The steps the warp, spawn and new-game walks of ScriptWarps.hpp share: what ends or loads a
// section, the instruction at a place and the script and map a SET_SCRIPT loads.
namespace dwe::formats::script::warp_walk {

constexpr std::string_view ScriptOperand = "script";
constexpr std::string_view MapOperand = "map";
constexpr std::string_view OffsetKey = "offset";

bool loadsScript(const ListingInstruction& instruction);
bool endsSection(const ListingInstruction& instruction);

const ListingInstruction* instructionAt(const ScriptLookup& lookup, const ScriptPlace& place);

// The offset of an instruction, for the documents: nothing when the script's listing has none of
// its own (WalkableScript::offsets).
std::optional<std::uint32_t> offsetAt(const ScriptLookup& lookup, const ScriptPlace& place);

// The script and map a SET_SCRIPT loads.
struct Load {
  std::uint16_t script = 0;
  std::uint16_t map = 0;
};

std::optional<Load> loadOf(const ScriptLookup& lookup, const GuardedInstruction& found);

bool hasGuard(const PathGuard& guard);

} // namespace dwe::formats::script::warp_walk
