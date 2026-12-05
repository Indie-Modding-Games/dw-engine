#pragma once

#include <ScriptListing.hpp>
#include <ScriptLuaEmitter.hpp>
#include <ScriptStructuring.hpp>

#include <optional>
#include <string>
#include <vector>

#include "script/LuaEmitInstructions.hpp"
#include "script/LuaEmitText.hpp"

namespace dwe::formats::script::lua_emit {

// The Lua of a routine's structured statements: runs, IFs, loops, choices, tail calls and state
// machines.
class LuaEmitStatements {
public:
  LuaEmitStatements(const ScriptListing& listing, const StructuredScript& script,
                    const LuaModuleName& name, LuaEmitText& out)
      : listing_(&listing), script_(&script), out_(&out),
        instructions_(listing, script, name, out) {}

  void writeList(const StatementList& list);

private:
  struct Loop {
    bool machine = false;
    std::string name; // a machine's state variable
    bool breaksOut = false;
  };

  void block(const StatementList& list);
  void write(const RunStatement& run, bool last);
  void write(const IfStatement& statement, bool last);
  void write(const LoopStatement& statement, bool last);
  void write(const BreakStatement& statement, bool last);
  void write(const ChoiceStatement& statement, bool last);
  void write(const TailCallStatement& statement, bool last);
  void write(const StateMachineStatement& machine, bool last);
  void write(const SetStateStatement& statement, bool last);
  std::optional<std::string> choiceValue(const ListingInstruction& instruction,
                                         const ChoiceStatement& statement);
  void writeArms(const ChoiceStatement& statement, const std::string& value, bool guardsCancel);

  const ScriptListing* listing_;
  const StructuredScript* script_;
  LuaEmitText* out_;
  LuaEmitInstructions instructions_;
  int machines_ = 0;
  std::vector<Loop> loops_;
};

} // namespace dwe::formats::script::lua_emit
