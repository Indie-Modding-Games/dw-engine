#pragma once

#include <ScriptDisassembly.hpp>
#include <ScriptListing.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "LuaAst.hpp"

// What the reader reads out of the syntax tree: the names the modules use, the shapes of the
// emitter's statements and the instructions they stand for.
namespace dwe::formats::script::lua {

inline constexpr std::string_view RoutinesTable = "routines";
inline constexpr std::string_view StoryTable = "story";
inline constexpr std::string_view EndedName = "ENDED";
// The names of story's that the modules give locals of (lua_emitter.hpp).
inline constexpr std::array<std::string_view, 3> StoryConstants = {EndedName, "PLAYER", "PARTNER"};
inline constexpr std::string_view CancelClosesChoiceName = "cancel_closes_choice";
inline constexpr std::string_view RoutinePrefix = "at_";

// The first error met while reading a tree, "line N: ...".
struct LiftErrors {
  std::optional<std::string> error;

  void fail(std::size_t line, std::string_view message);
  [[nodiscard]] bool failed() const { return error.has_value(); }
};

// A statement's value; nil for one without (the parser gives a value to every kind that has one).
const LuaExpression& valueOf(const LuaStatement& statement);

// The expression inside any parentheses.
const LuaExpression& unwrap(const LuaExpression& expression);

bool isCallOf(const LuaExpression& expression, std::string_view object);
bool isName(const LuaExpression& expression, std::string_view name);

// `if story.cancel_closes_choice() then return ENDED end`, the first line the emitter writes in the
// cancel arm of a selection without its end marker (CancelGuard).
bool isCancelGuard(const LuaStatement& statement);

// `<name> == <number>`, the arm test of a choice or a state machine.
std::optional<std::int64_t> armOf(const LuaExpression& condition, std::string_view variable);

// `routines.<name>` of the section table that a module returns: the entries of its `sections`.
const LuaExpression* returnedSections(const LuaExpression& table);

// The arguments of an op or an IF entry in the order of its operands, from their values by name; an
// operand without one is 0.
std::vector<Argument> argumentsOf(const std::vector<OperandField>& fields,
                                  const std::map<std::string_view, std::int32_t>& values);

// What withFlow fills in from the operands: the section of another script a FileCall or a FileJump
// runs.
void addReference(ListingInstruction& instruction);

// An instruction with only its op and flow role.
ListingInstruction instructionOf(std::string op, FlowRole role);

} // namespace dwe::formats::script::lua
