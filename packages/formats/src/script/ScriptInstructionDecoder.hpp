#pragma once

#include <ScriptDisassembly.hpp>

#include <cstddef>
#include <optional>
#include <span>
#include <string>

// Decodes one instruction of a script: its fixed operands, then the variable parts of
// SET_SELECTION, SWITCH, IF, SHOW_TEXTBOX and DATA.
namespace dwe::formats::script::disassembly {

// Why an instruction did not decode; the sweep stops there.
struct DecodeError {
  std::string message;
};

// Decodes the instruction at an offset into `instruction`, its size included.
std::optional<DecodeError> decodeInstruction(std::span<const std::byte> script,
                                             Instruction& instruction, ScriptDialect dialect);

} // namespace dwe::formats::script::disassembly
