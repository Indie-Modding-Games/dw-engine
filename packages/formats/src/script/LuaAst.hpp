#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// The syntax tree of the Lua the story reader takes.
namespace dwe::formats::script::lua {

// A key of a table constructor: a name (script = ...) or a number in brackets ([0x0051] = ...).
struct TableKey {
  std::string name;
  std::optional<std::int64_t> index;
};

struct LuaExpression {
  enum class Kind : std::uint8_t {
    Number,
    String,
    Name,
    Nil,
    True,
    False,
    Field, // object.name
    Call,  // [object.]name(operands)
    Not,
    Negate,
    Add,
    And,
    Or,
    Compare, // operands[0] text operands[1]
    Parenthesized,
    Table,
  };
  Kind kind = Kind::Nil;
  std::size_t line = 0;
  std::int64_t number = 0;
  std::string text;   // a Name, a String, a Field's or a Call's name, a Compare's operator
  std::string object; // a Field's or a Call's table, if any
  std::vector<LuaExpression> operands;
  std::vector<TableKey> keys; // a Table's, one per operand
};

inline LuaExpression expressionOf(LuaExpression::Kind kind, std::size_t line) {
  LuaExpression result;
  result.kind = kind;
  result.line = line;
  return result;
}

struct LuaStatement;
using LuaBlock = std::vector<LuaStatement>;

struct LuaClause {
  std::size_t line = 0;
  LuaExpression condition;
  LuaBlock body;
};

struct LuaStatement {
  enum class Kind : std::uint8_t { Call, If, While, Do, Break, Return, Local, Assign, Function };
  Kind kind = Kind::Call;
  std::size_t line = 0;
  // Call: the call; While: the condition; Return: the value; Local, Assign: the value.
  std::optional<LuaExpression> value;
  std::string name; // Local and Assign: the variable; Function: its name, "routines.at_0040"
  std::vector<std::string> parameters; // Function
  std::vector<LuaClause> clauses;      // If: the if and every elseif
  bool hasElse = false;
  LuaBlock otherwise; // If: the else
  LuaBlock body;      // While, Do, Function
};

} // namespace dwe::formats::script::lua
