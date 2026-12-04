#pragma once

#include <dwe/core/error.hpp>
#include <dwe/formats/script/lua_reader.hpp>
#include <dwe/formats/script/structuring.hpp>

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "LuaAst.hpp"
#include "LuaListingBuilder.hpp"
#include "LuaStoryCalls.hpp"
#include "LuaValues.hpp"

// From a module's syntax tree back to the listing and the structure the walks read.
namespace dwe::formats::script::lua {

// A function of the module, routines.<name>.
struct Function {
  std::string name;
  const LuaStatement* statement = nullptr;
  std::size_t entry = 0; // the pending instruction it starts at
};

// The statements of the functions' bodies.
class StatementLifter {
public:
  StatementLifter(std::span<const Function> functions, ListingBuilder& builder, LiftErrors& errors,
                  std::span<const std::string> species)
      : functions_(functions), builder_(&builder), errors_(&errors), calls_(errors, species) {}

  void liftBlock(const LuaBlock& block, StatementList& out);

private:
  void run(std::size_t line, ListingInstruction instruction, StatementList& out);
  std::optional<std::size_t> routineEntry(const LuaExpression& call);
  void liftStatement(const LuaStatement& statement, StatementList& out);
  void liftAssign(const LuaStatement& statement, StatementList& out);
  void liftCall(const LuaStatement& statement, StatementList& out);
  void liftRoutineCall(std::size_t line, const LuaExpression& call, StatementList& out);
  void liftReturn(const LuaStatement& statement, StatementList& out);
  void liftIf(const LuaStatement& statement, StatementList& out);
  IfStatement liftClause(const LuaStatement& statement, std::size_t index);
  void liftDo(const LuaStatement& statement, StatementList& out);
  void liftChoice(const LuaStatement& statement, StatementList& out);
  void liftMachine(const LuaStatement& statement, StatementList& out);
  void liftStates(const LuaStatement& dispatch, const std::string& variable,
                  StateMachineStatement& machine);

  std::span<const Function> functions_;
  ListingBuilder* builder_;
  LiftErrors* errors_;
  StoryCalls calls_;
  // The variables of the state machines being read, innermost last.
  std::vector<std::string> machines_;
};

// A whole module: its functions, the returned table and the listing they make.
class Lifter {
public:
  Lifter(const LuaBlock& chunk, const LuaLineMap* lines, std::span<const std::string> species)
      : chunk_(&chunk), lines_(lines), species_(species), builder_(lines) {}

  core::Result<LuaListing> lift();
  // Why the line map does not match the module, if it does not.
  [[nodiscard]] const std::optional<std::string>& inconsistency() const {
    return builder_.inconsistency();
  }

private:
  const LuaStatement* readTop();
  void readReturnedTable(const LuaExpression& table, LuaListing& result);

  const LuaBlock* chunk_;
  const LuaLineMap* lines_;
  std::span<const std::string> species_;
  std::vector<Function> functions_;
  ListingBuilder builder_;
  LiftErrors errors_;
};

// The function of routines.<name>, if the module defines one.
const Function* functionNamed(std::span<const Function> functions, std::string_view name);

} // namespace dwe::formats::script::lua
