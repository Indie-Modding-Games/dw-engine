#include "script/LuaEmitInstructions.hpp"

#include <ScriptStoryApiNames.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "listing_vocabulary.hpp"

namespace dwe::formats::script::lua_emit {

namespace {

bool listed(const Argument& argument) {
  return argument.kind != ArgumentKind::Pad && argument.kind != ArgumentKind::Label;
}

// The operand names after a call with more than one, so the line reads without the listing.
std::string operandNames(const ListingInstruction& instruction) {
  std::vector<std::string_view> names;
  for (const Argument& argument : instruction.arguments) {
    if (listed(argument)) {
      names.push_back(storyOperandName(argument.name));
    }
  }
  if (names.size() < 2) {
    return {};
  }
  std::string out = " -- ";
  for (std::size_t index = 0; index < names.size(); ++index) {
    out += (index == 0 ? "" : ", ") + std::string{names[index]};
  }
  return out;
}

std::string errorCall(std::string_view message) {
  return std::format("error({})", luaString(message));
}

} // namespace

std::string LuaEmitInstructions::speciesOperand(std::int32_t number) const {
  const std::span<const std::string> ids = name_->species;
  if (number < 0 || std::cmp_greater_equal(number, ids.size()) ||
      ids[static_cast<std::size_t>(number)].empty()) {
    return std::to_string(number);
  }
  return std::format("\"{}\"", ids[static_cast<std::size_t>(number)]);
}

// The operands of a call: pads and labels left out, an entity by its name, a species by its id.
std::string LuaEmitInstructions::operands(const ListingInstruction& instruction) const {
  std::string out;
  for (const Argument& argument : instruction.arguments) {
    if (!listed(argument)) {
      continue;
    }
    if (!out.empty()) {
      out += ", ";
    }
    if (argument.kind == ArgumentKind::Entity && argument.value == vocabulary::PlayerEntity) {
      out += "PLAYER";
    } else if (argument.kind == ArgumentKind::Entity &&
               argument.value == vocabulary::PartnerEntity) {
      out += "PARTNER";
    } else if (argument.kind == ArgumentKind::Species) {
      out += speciesOperand(argument.value);
    } else {
      out += std::to_string(argument.value);
    }
  }
  return out;
}

std::string LuaEmitInstructions::call(const ListingInstruction& instruction) const {
  return std::format("story.{}({})", storyFunctionName(instruction.op), operands(instruction));
}

std::string LuaEmitInstructions::textKey(const ListingInstruction& instruction) {
  return out_->textKey(name_->textSource, instruction);
}

// A call of a subroutine: it must start one of the script's routines.
void LuaEmitInstructions::writeCall(const ListingInstruction& instruction) {
  const std::uint32_t at = instruction.offset;
  const auto target =
      instruction.targets.empty() ? std::nullopt : std::optional{instruction.targets.front()};
  const auto index = target ? listing_->indexAt(*target) : std::nullopt;
  const bool startsRoutine =
      index && std::ranges::any_of(script_->routines, [&](const StructuredRoutine& routine) {
        return routine.instruction == *index;
      });
  if (!startsRoutine) {
    out_->setError(std::format("the jump_and_link at {:#06x} does not go to a subroutine", at));
    return;
  }
  out_->line(std::format("if {}() == ENDED then return ENDED end -- {}", routineName(*target),
                         storyFunctionName(instruction.op)),
             at);
}

void LuaEmitInstructions::write(const ListingInstruction& instruction, bool last) {
  const std::uint32_t at = instruction.offset;
  if (!opcodeNamed(instruction.op) || !isIdentifier(instruction.op)) {
    out_->line(errorCall(std::format("{} {:#06x}: {} is not an instruction the interpreter has",
                                     name_->source, at, instruction.op)),
               at);
    return;
  }
  switch (instruction.role) {
  case FlowRole::Plain:
    out_->line(instruction.text ? std::format("story.{}({})", storyFunctionName(instruction.op),
                                              textKey(instruction))
                                : call(instruction) + operandNames(instruction),
               at);
    return;
  case FlowRole::LoadScript:
    out_->line(call(instruction) + operandNames(instruction), at);
    return;
  case FlowRole::Call:
    writeCall(instruction);
    return;
  case FlowRole::FileCall:
    out_->line(std::format("if {} == ENDED then return ENDED end", call(instruction)) +
                   operandNames(instruction),
               at);
    return;
  case FlowRole::FileJump:
  case FlowRole::MapChange:
    out_->finalLine("return " + call(instruction), at, last);
    return;
  case FlowRole::Return:
    out_->finalLine("return -- " + std::string{storyFunctionName(instruction.op)}, at, last);
    return;
  case FlowRole::EndSection:
  case FlowRole::EndScript:
    out_->finalLine("return ENDED -- " + std::string{storyFunctionName(instruction.op)}, at, last);
    return;
  case FlowRole::Data:
    out_->line(errorCall(std::format("{} {:#06x}: a data block is not code", name_->source, at)),
               at);
    return;
  case FlowRole::Jump:
  case FlowRole::If:
  case FlowRole::Switch:
  case FlowRole::Selection:
    // The structure stands for these; they are never in a run.
    out_->setError(std::format("a run holds the {} at {:#06x}", instruction.op, at));
    return;
  }
}

} // namespace dwe::formats::script::lua_emit
