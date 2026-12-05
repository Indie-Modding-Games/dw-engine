#pragma once

#include <ScriptListing.hpp>
#include <ScriptLuaEmitter.hpp>
#include <ScriptStructuring.hpp>

#include <cstdint>
#include <string>

#include "script/LuaEmitText.hpp"

namespace dwe::formats::script::lua_emit {

// The Lua line of each instruction of a run: a call of the story API with its operands, a call of
// a subroutine, or the return that ends the routine.
class LuaEmitInstructions {
public:
  LuaEmitInstructions(const ScriptListing& listing, const StructuredScript& script,
                      const LuaModuleName& name, LuaEmitText& out)
      : listing_(&listing), script_(&script), name_(&name), out_(&out) {}

  void write(const ListingInstruction& instruction, bool last);

  // Keeps the instruction's text; gives its key as a Lua string.
  std::string textKey(const ListingInstruction& instruction);

  [[nodiscard]] const LuaModuleName& name() const { return *name_; }

private:
  [[nodiscard]] std::string operands(const ListingInstruction& instruction) const;
  [[nodiscard]] std::string speciesOperand(std::int32_t number) const;
  [[nodiscard]] std::string call(const ListingInstruction& instruction) const;
  void writeCall(const ListingInstruction& instruction);

  const ScriptListing* listing_;
  const StructuredScript* script_;
  const LuaModuleName* name_;
  LuaEmitText* out_;
};

} // namespace dwe::formats::script::lua_emit
