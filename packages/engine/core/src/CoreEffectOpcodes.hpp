#pragma once

#include <cstdint>

// The opcodes of the effect scripts (battle_effect.c: BTL_runEFEScript through BTL_jtbl_80073604),
// shared by the extraction (formats) and the battle (assets) so the two read the scripts the same
// way.
namespace dwe::core {

enum class EffectOpcode : std::uint8_t {
  LoadImmediate = 0x00, // register = value
  LoadVariable = 0x01,  // register = variable
  LoadRandom = 0x02,    // register = rand()
  LoadIndexed = 0x03,   // register = table[index variable]
  ApplyOperator = 0x04, // variable <operator>= register
  Stop = 0x05,          // ends the script; 0x06 and 0x08 run the same handler
  Stop6 = 0x06,
  BranchIf = 0x07, // goes to the target when (variable <comparison> register) holds
  Stop8 = 0x08,
  Jump = 0x09,
  PushImmediate = 0x0A,
  PushVariable = 0x0B,
  PushAddress = 0x0C, // pushes the address of a variable or of data
  Call = 0x0D,
  SubOp = 0x0E, // runs one of the 97 sub-ops, which take their arguments from the stack
  Return = 0x0F,
  PopToVariable = 0x10,
  Spawn = 0x11, // starts a sub-effect on the first free instance of a table
};

} // namespace dwe::core
