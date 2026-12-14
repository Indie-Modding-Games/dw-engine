#include "script/ScriptInstructionDecoder.hpp"

#include <ByteReader.hpp>
#include <TextGameText.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <vector>

#include "script/ScriptOpcodes.hpp"

namespace dwe::formats::script::disassembly {

namespace {

using enum ArgumentKind;

std::size_t fieldSize(ArgumentKind kind) {
  switch (kind) {
  case U16:
  case S16:
  case Trigger:
  case Label:
  case WideSpecies:
    return 2;
  case S32:
    return 4;
  case Pad:
  case U8:
  case Pstat:
  case Entity:
  case Species:
  case WideRegister:
    return 1;
  }
  return 1;
}

// Reads the fields of an instruction one after another.
class Reader {
public:
  Reader(std::span<const std::byte> script, Instruction& instruction)
      : bytes_(script), instruction_(&instruction), at_(instruction.offset) {}

  [[nodiscard]] std::uint32_t at() const { return at_; }

  // Reads a field; a pad that is not 0 is kept, other fields become arguments.
  std::optional<std::int32_t> field(ArgumentKind kind, std::string_view name) {
    const std::size_t size = fieldSize(kind);
    if (!bytes_.contains(at_, size)) {
      return std::nullopt;
    }
    std::int32_t value = 0;
    switch (size) {
    case 1:
      value = bytes_.u8(at_).value_or(0);
      break;
    case 2: {
      const std::uint16_t half = bytes_.u16(at_).value_or(0);
      value = kind == S16 ? static_cast<std::int16_t>(half) : half;
      break;
    }
    default:
      value = bytes_.s32(at_).value_or(0);
      break;
    }
    if (kind == Pad) {
      if (value != 0) {
        instruction_->pads.push_back(
            PadByte{.offset = static_cast<std::uint8_t>(at_ - instruction_->offset),
                    .value = static_cast<std::uint8_t>(value)});
      }
    } else if (!name.empty()) {
      instruction_->arguments.push_back(Argument{.name = name, .kind = kind, .value = value});
    }
    at_ += static_cast<std::uint32_t>(size);
    return value;
  }

  [[nodiscard]] std::optional<std::uint8_t> peek() const { return bytes_.u8(at_); }

  void skip(std::uint32_t count) { at_ += count; }

private:
  ByteReader bytes_;
  Instruction* instruction_;
  std::uint32_t at_;
};

constexpr std::array<std::string_view, 6> CompareNames = {"eq", "ne", "ge", "le", "gt", "lt"};

// The test of an IF entry by its code: bits 3-5 pick the kind and, for the extended kind 0x20, the
// low bits the test.
std::optional<ConditionTest> conditionTestOf(std::uint8_t code, ScriptDialect dialect) {
  constexpr std::array<ConditionTest, 4> Kinds = {ConditionTest::Trigger, ConditionTest::Pstat,
                                                  ConditionTest::GotoIfTrue,
                                                  ConditionTest::GotoIfFalse};
  constexpr std::array<ConditionTest, 6> Extended = {
      ConditionTest::Stat,      ConditionTest::Card,      ConditionTest::Move,
      ConditionTest::Condition, ConditionTest::ItemCount, ConditionTest::Money};
  constexpr unsigned KindShift = 3;
  constexpr unsigned KindMask = 0x07U;
  constexpr unsigned ExtendedKind = 4;
  constexpr unsigned LowMask = 0x07U;
  const unsigned kind = (code >> KindShift) & KindMask;
  if (kind < Kinds.size()) {
    return Kinds.at(kind);
  }
  const unsigned low = code & LowMask;
  if (kind == ExtendedKind && low < Extended.size()) {
    return Extended.at(low);
  }
  constexpr unsigned WideItemCountLow = 6;
  constexpr unsigned WideRegisterLow = 7;
  if (kind == ExtendedKind && dialect == ScriptDialect::Extended) {
    if (low == WideItemCountLow) {
      return ConditionTest::WideItemCount;
    }
    if (low == WideRegisterLow) {
      return ConditionTest::WideRegister;
    }
  }
  return std::nullopt;
}

std::optional<DecodeError> pastTheEnd(std::string_view what) {
  return DecodeError{std::format("{} runs past the end of the script", what)};
}

std::optional<DecodeError> operandsPastTheEnd(std::string_view name) {
  return DecodeError{std::format("the operands of {} run past the end of the script", name)};
}

DecodeError badCompare(std::uint8_t code, std::int32_t compare) {
  return DecodeError{
      std::format("IF test {:#04x} compares with operator {}, which has no case", code, compare)};
}

Combine combineOf(std::uint8_t code) {
  if ((code & 0x80U) != 0) {
    return Combine::And;
  }
  if ((code & 0x40U) != 0) {
    return Combine::Or;
  }
  return Combine::Replace;
}

// Reads one IF entry at its code; its arguments go to the condition, not to the instruction.
std::optional<DecodeError> decodeEntry(Reader& reader, Instruction& instruction, std::uint8_t code,
                                       ScriptDialect dialect) {
  const auto test = conditionTestOf(code, dialect);
  if (!test) {
    return DecodeError{std::format("IF test {:#04x} is not one the interpreter has", code)};
  }
  const unsigned low = code & 0x07U;
  if (*test == ConditionTest::Pstat && low >= CompareNames.size()) {
    return badCompare(code, static_cast<std::int32_t>(low));
  }
  const std::size_t before = instruction.arguments.size();
  reader.skip(1);
  bool complete = reader.field(Pad, "").has_value();
  for (const Field& field : conditionPayload(*test)) {
    complete = complete && reader.field(field.kind, field.name).has_value();
  }
  if (!complete) {
    return pastTheEnd("the IF");
  }
  const auto first = instruction.arguments.begin() + static_cast<std::ptrdiff_t>(before);
  const auto compare =
      std::find_if(first, instruction.arguments.end(), [](const Argument& argument) {
        return argument.name == "compare" && (argument.value & 0x07) >= std::ssize(CompareNames);
      });
  if (compare != instruction.arguments.end()) {
    return badCompare(code, compare->value & 0x07);
  }
  Condition condition{
      .code = code, .test = *test, .combine = combineOf(code), .arguments = {}, .species = {}};
  condition.arguments.assign(first, instruction.arguments.end());
  instruction.arguments.erase(first, instruction.arguments.end());
  instruction.conditions.push_back(std::move(condition));
  return std::nullopt;
}

// Reads the entries of an IF after its pad(), up to the 0x19 entry that ends it.
std::optional<DecodeError> decodeIf(Reader& reader, Instruction& instruction,
                                    ScriptDialect dialect) {
  while (true) {
    const auto code = reader.peek();
    if (!code) {
      return pastTheEnd("the IF");
    }
    if (*code == If) {
      reader.skip(1);
      return reader.field(Pad, "") ? std::nullopt : pastTheEnd("the IF");
    }
    if (auto error = decodeEntry(reader, instruction, *code, dialect)) {
      return error;
    }
  }
}

std::optional<DecodeError> decodeText(std::span<const std::byte> script, Reader& reader,
                                      Instruction& instruction, ScriptDialect dialect) {
  const auto form = dialect == ScriptDialect::Extended ? text::ScriptTextForm::PackedAscii
                                                       : text::ScriptTextForm::Cells;
  const auto text = text::decodeScriptText(script.subspan(reader.at()), form);
  if (!text) {
    return DecodeError{std::format("text: {}", text.error().message)};
  }
  instruction.text = text->text;
  reader.skip(static_cast<std::uint32_t>(text->size));
  return std::nullopt;
}

// The targets of SET_SELECTION and SWITCH, as many as their last fixed operand says.
std::optional<DecodeError> decodeTargets(Reader& reader, Instruction& instruction,
                                         std::string_view name) {
  const auto count = static_cast<std::size_t>(instruction.arguments.back().value);
  instruction.arguments.pop_back();
  for (std::size_t i = 0; i < count; ++i) {
    const auto target = reader.field(U16, "");
    if (!target) {
      return operandsPastTheEnd(name);
    }
    instruction.targets.push_back(static_cast<std::uint16_t>(*target));
  }
  return std::nullopt;
}

// The options, then a SHOW_TEXTBOX word that scriptShowSelection counts as one more table entry.
std::optional<DecodeError> decodeSelection(std::span<const std::byte> script, Reader& reader,
                                           Instruction& instruction, std::string_view name,
                                           ScriptDialect dialect) {
  if (auto error = decodeTargets(reader, instruction, name)) {
    return error;
  }
  if (reader.peek() != ShowTextbox) {
    return DecodeError{"SET_SELECTION is not followed by its SHOW_TEXTBOX word"};
  }
  reader.skip(1);
  if (!reader.field(Pad, "")) {
    return operandsPastTheEnd(name);
  }
  if (auto error = decodeText(script, reader, instruction, dialect)) {
    return error;
  }
  ByteReader bytes{script};
  if (bytes.u8(reader.at()) == SelectionEndMarker && bytes.u8(reader.at() + 1) == 0) {
    instruction.selectionEndMarker = true;
    reader.skip(2);
  }
  return std::nullopt;
}

std::optional<DecodeError> decodeData(Reader& reader, Instruction& instruction) {
  while (true) {
    const auto byte = reader.peek();
    if (!byte) {
      return pastTheEnd("DATA");
    }
    instruction.data.push_back(*byte);
    reader.skip(1);
    if (*byte == DataEnd) {
      return std::nullopt;
    }
  }
}

// The variable part after the fixed operands, for the opcodes that have one.
std::optional<DecodeError> decodeVariablePart(std::span<const std::byte> script, Reader& reader,
                                              Instruction& instruction, std::string_view name,
                                              ScriptDialect dialect) {
  switch (instruction.opcode) {
  case SetSelection:
    return decodeSelection(script, reader, instruction, name, dialect);
  case Switch:
    return decodeTargets(reader, instruction, name);
  case If:
    return decodeIf(reader, instruction, dialect);
  case ShowTextbox:
    return decodeText(script, reader, instruction, dialect);
  case Data:
    return decodeData(reader, instruction);
  default:
    return std::nullopt;
  }
}

} // namespace

std::optional<DecodeError> decodeInstruction(std::span<const std::byte> script,
                                             Instruction& instruction, ScriptDialect dialect) {
  const OpcodeInfo* info = findOpcode(instruction.opcode);
  if (info == nullptr || (info->extended && dialect != ScriptDialect::Extended)) {
    return DecodeError{
        std::format("opcode {:#04x} is not one the interpreter dispatches", instruction.opcode)};
  }
  Reader reader{script, instruction};
  reader.skip(1);
  for (const Field& field : info->layout()) {
    if (!reader.field(field.kind, field.name)) {
      return operandsPastTheEnd(info->name);
    }
  }
  if (auto error = decodeVariablePart(script, reader, instruction, info->name, dialect)) {
    return error;
  }
  instruction.size = reader.at() - instruction.offset;
  return std::nullopt;
}

} // namespace dwe::formats::script::disassembly
