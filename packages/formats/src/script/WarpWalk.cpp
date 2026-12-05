#include "script/WarpWalk.hpp"

namespace dwe::formats::script::warp_walk {

bool loadsScript(const ListingInstruction& instruction) {
  return instruction.role == FlowRole::LoadScript;
}

bool endsSection(const ListingInstruction& instruction) {
  return instruction.role == FlowRole::EndSection || instruction.role == FlowRole::EndScript ||
         instruction.role == FlowRole::MapChange;
}

const ListingInstruction* instructionAt(const ScriptLookup& lookup, const ScriptPlace& place) {
  const auto code = lookup(place.script);
  if (!code || code->listing == nullptr ||
      place.instruction >= code->listing->instructions.size()) {
    return nullptr;
  }
  return &code->listing->instructions[place.instruction];
}

std::optional<std::uint32_t> offsetAt(const ScriptLookup& lookup, const ScriptPlace& place) {
  const auto code = lookup(place.script);
  const ListingInstruction* instruction = instructionAt(lookup, place);
  if (!code || !code->offsets || instruction == nullptr) {
    return std::nullopt;
  }
  return instruction->offset;
}

std::optional<Load> loadOf(const ScriptLookup& lookup, const GuardedInstruction& found) {
  const ListingInstruction* instruction = instructionAt(lookup, found.place);
  if (instruction == nullptr) {
    return std::nullopt;
  }
  const auto script = instruction->argument(ScriptOperand);
  const auto map = instruction->argument(MapOperand);
  if (!script || !map) {
    return std::nullopt;
  }
  return Load{.script = static_cast<std::uint16_t>(*script),
              .map = static_cast<std::uint16_t>(*map)};
}

bool hasGuard(const PathGuard& guard) {
  return guard.unstructured || !guard.terms.empty();
}

} // namespace dwe::formats::script::warp_walk
