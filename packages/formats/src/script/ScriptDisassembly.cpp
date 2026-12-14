#include <ByteReader.hpp>
#include <ScriptDisassembly.hpp>

#include <algorithm>
#include <format>
#include <set>

#include "script/ScriptInstructionDecoder.hpp"
#include "script/ScriptOpcodes.hpp"

namespace dwe::formats::script {

namespace {

using namespace disassembly;
using enum ArgumentKind;

// Whether the next instruction can run after one with this role.
constexpr bool fallsThrough(FlowRole role) {
  switch (role) {
  case FlowRole::Jump:
  case FlowRole::Return:
  case FlowRole::FileJump:
  case FlowRole::Switch:
  case FlowRole::Data:
  case FlowRole::EndSection:
  case FlowRole::EndScript:
    return false;
  case FlowRole::MapChange:
    // Nothing after a map change runs, but the sweep counted the code after it as reachable before
    // the role existed, and that count is in the listing (unreachable_instructions), which must not
    // change.
  default:
    return true;
  }
}

// Every offset an instruction can jump to.
std::vector<std::uint16_t> targetsOf(const Instruction& instruction) {
  std::vector<std::uint16_t> targets = instruction.targets;
  const auto addLabels = [&targets](const std::vector<Argument>& arguments) {
    for (const Argument& argument : arguments) {
      if (argument.kind == Label) {
        targets.push_back(static_cast<std::uint16_t>(argument.value));
      }
    }
  };
  addLabels(instruction.arguments);
  for (const Condition& condition : instruction.conditions) {
    addLabels(condition.arguments);
  }
  return targets;
}

// Counts the instructions that no flow from a section entry reaches.
std::size_t countUnreachable(const Disassembly& disassembly) {
  const auto& instructions = disassembly.instructions;
  const auto indexOf = [&instructions](std::uint32_t offset) -> std::optional<std::size_t> {
    const auto found = std::ranges::lower_bound(instructions, offset, {}, &Instruction::offset);
    if (found == instructions.end() || found->offset != offset) {
      return std::nullopt;
    }
    return static_cast<std::size_t>(found - instructions.begin());
  };
  std::vector<bool> reached(instructions.size(), false);
  std::vector<std::uint32_t> work;
  work.reserve(disassembly.header.sections.size());
  for (const ScriptSection& section : disassembly.header.sections) {
    work.push_back(section.offset);
  }
  while (!work.empty()) {
    auto index = indexOf(work.back());
    work.pop_back();
    while (index && !reached[*index]) {
      reached[*index] = true;
      const Instruction& instruction = instructions[*index];
      const auto targets = targetsOf(instruction);
      work.insert(work.end(), targets.begin(), targets.end());
      if (!fallsThrough(findOpcode(instruction.opcode)->flow)) {
        break;
      }
      index = *index + 1 < instructions.size() ? std::optional{*index + 1} : std::nullopt;
    }
  }
  return static_cast<std::size_t>(std::ranges::count(reached, false));
}

std::vector<OperandField> namedFields(std::span<const Field> fields) {
  std::vector<OperandField> named;
  for (const Field& field : fields) {
    if (field.kind != Pad) {
      named.push_back({.name = field.name, .kind = field.kind});
    }
  }
  return named;
}

} // namespace

std::string_view opcodeName(std::uint8_t opcode) {
  const OpcodeInfo* info = findOpcode(opcode);
  return info == nullptr ? std::string_view{} : info->name;
}

std::optional<std::uint8_t> opcodeNamed(std::string_view name) {
  const OpcodeInfo* info = findOpcode(name);
  return info == nullptr ? std::nullopt : std::optional{info->code};
}

std::vector<OperandField> opcodeOperands(std::uint8_t opcode) {
  const OpcodeInfo* info = findOpcode(opcode);
  if (info == nullptr) {
    return {};
  }
  std::span<const Field> layout = info->layout();
  // The last field of SET_SELECTION and SWITCH is how many targets follow, which the targets imply.
  if (opcode == SetSelection || opcode == Switch) {
    layout = layout.first(layout.size() - 1);
  }
  return namedFields(layout);
}

std::vector<OperandField> conditionOperands(ConditionTest test) {
  return namedFields(conditionPayload(test));
}

FlowRole opcodeFlowRole(std::uint8_t opcode) {
  const OpcodeInfo* info = findOpcode(opcode);
  return info == nullptr ? FlowRole::Plain : info->flow;
}

namespace {

// Where an extended script ends without END_SCRIPT: past every target, at the end of its bytes or
// where only its zero fill follows.
bool extendedEnd(std::span<const std::byte> script, ScriptDialect dialect, std::uint32_t at,
                 std::uint32_t farthest) {
  return dialect == ScriptDialect::Extended && at > farthest &&
         std::ranges::all_of(script.subspan(std::min<std::size_t>(at, script.size())),
                             [](std::byte b) { return b == std::byte{0}; });
}

// A section or target past codeEnd is left to the unknown that stopped the sweep.
void checkLabels(Disassembly& disassembly) {
  for (const std::uint16_t offset : disassembly.labels) {
    if (offset >= disassembly.codeEnd) {
      continue;
    }
    const bool onInstruction = std::ranges::binary_search(
        disassembly.instructions, std::uint32_t{offset}, {}, &Instruction::offset);
    if (!onInstruction) {
      disassembly.unknowns.push_back(
          std::format("{:#06x}: a section or target that is not an instruction", offset));
    }
  }
}

} // namespace

core::Result<Disassembly> disassembleScript(std::span<const std::byte> script,
                                            ScriptDialect dialect) {
  auto header = readScriptHeader(script);
  if (!header) {
    return std::unexpected{header.error()};
  }
  Disassembly disassembly;
  disassembly.header = std::move(*header);
  std::set<std::uint16_t> labels;
  std::uint32_t farthest = 0;
  for (const ScriptSection& section : disassembly.header.sections) {
    labels.insert(section.offset);
    farthest = std::max<std::uint32_t>(farthest, section.offset);
  }
  const ByteReader bytes{script};
  std::uint32_t at = disassembly.header.codeStart;
  while (true) {
    if (extendedEnd(script, dialect, at, farthest)) {
      break;
    }
    const auto opcode = bytes.u8(at);
    if (!opcode) {
      disassembly.unknowns.push_back(std::format(
          "{:#06x}: the code reaches the end of the script without an END_SCRIPT past its targets",
          at));
      break;
    }
    Instruction instruction;
    instruction.offset = at;
    instruction.opcode = *opcode;
    if (const auto error = decodeInstruction(script, instruction, dialect)) {
      disassembly.unknowns.push_back(std::format("{:#06x}: {}; {} bytes from here are not decoded",
                                                 at, error->message, script.size() - at));
      break;
    }
    at += instruction.size;
    bool desync = false;
    if (at % 2 != 0) {
      // The pad after a 1-byte instruction. DATA is read a byte at a time, so the arena scripts
      // pack their blocks one after another at any offset; anything else at an odd offset would
      // break the aligned reads.
      const auto next = bytes.u8(at);
      if (next == 0) {
        ++instruction.size;
        ++at;
      } else {
        desync = next.has_value() && *next != Data;
      }
    }
    for (const std::uint16_t target : targetsOf(instruction)) {
      labels.insert(target);
      farthest = std::max<std::uint32_t>(farthest, target);
    }
    const bool end = instruction.opcode == EndScript && at > farthest;
    disassembly.instructions.push_back(std::move(instruction));
    if (desync) {
      disassembly.unknowns.push_back(std::format(
          "{:#06x}: an instruction other than DATA starts at an odd offset; {} bytes from here are "
          "not decoded",
          at, script.size() - at));
      break;
    }
    if (end) {
      break;
    }
  }
  disassembly.codeEnd = at;
  disassembly.labels.assign(labels.begin(), labels.end());
  checkLabels(disassembly);
  disassembly.unreachable = countUnreachable(disassembly);
  return disassembly;
}

std::optional<std::int32_t> argumentNamed(std::span<const Argument> arguments,
                                          std::string_view name) {
  const auto found = std::ranges::find(arguments, name, &Argument::name);
  return found == arguments.end() ? std::nullopt : std::optional{found->value};
}

} // namespace dwe::formats::script
