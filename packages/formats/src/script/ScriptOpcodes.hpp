#pragma once

#include <ScriptDisassembly.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "listing_vocabulary.hpp"

// The opcodes the script interpreter dispatches: each one's name, flow role and fixed operands, and
// the operands of an IF entry.
namespace dwe::formats::script::disassembly {

struct Field {
  ArgumentKind kind = ArgumentKind::Pad;
  std::string_view name;
};

inline constexpr std::size_t MaxFields = 8;

struct OpcodeInfo {
  std::uint8_t code = 0;
  std::string_view name;
  FlowRole flow = FlowRole::Plain;
  std::array<Field, MaxFields> fields{};
  std::size_t fieldCount = 0;
  bool extended = false; // only in ScriptDialect::Extended

  [[nodiscard]] std::span<const Field> layout() const {
    return std::span{fields}.first(fieldCount);
  }
};

inline constexpr std::uint8_t SetSelection = vocabulary::SetSelectionOpcode;
inline constexpr std::uint8_t SelectionEndMarker = 0x12;
inline constexpr std::uint8_t Switch = 0x18;
inline constexpr std::uint8_t If = 0x19;
inline constexpr std::uint8_t ShowTextbox = vocabulary::ShowTextboxOpcode;
inline constexpr std::uint8_t Data = 0x6B;
inline constexpr std::uint8_t EndScript = 0xFF;
// DATA blocks end with 0xFF. Their readers (dget.c: isTournamentEnabled,
// tournamentCheckEligible...) stop at the first byte >= 0xFE, and a trigger list that starts with
// 0xFE stands for every trigger: "FE FF".
inline constexpr std::uint8_t DataEnd = 0xFF;

// By code: an extended opcode too, so that what decoded with ScriptDialect::Extended reads back;
// the decoder checks the dialect.
const OpcodeInfo* findOpcode(std::uint8_t code);
const OpcodeInfo* findOpcode(std::string_view name);

// The fields of an IF entry after its code and pad (script_interp.c: scriptIfInstruction,
// script_value.c: scriptCompare*).
std::vector<Field> conditionPayload(ConditionTest test);

} // namespace dwe::formats::script::disassembly
