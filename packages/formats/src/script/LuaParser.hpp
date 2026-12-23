#pragma once

#include <CoreError.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "LuaAst.hpp"
#include "LuaLexer.hpp"

namespace dwe::formats::script::lua {

// Walks a module's tokens and keeps the first error, as "<prefix><line>: ..." ("line 3: ..." for a
// module, "<patch>:3: ..." for a patch).
class ParseCursor {
public:
  explicit ParseCursor(std::vector<Token> tokens, std::string prefix = "line ");

  [[nodiscard]] const Token& peek(std::size_t ahead = 0) const;
  [[nodiscard]] const Token& previous() const;
  const Token& next();
  void skip(std::size_t count) { at_ += count; }
  [[nodiscard]] bool is(std::string_view text, std::size_t ahead = 0) const;
  bool accept(std::string_view text);
  // Takes `text`, or fails with what is there as show() writes it.
  void expect(std::string_view text);
  // A name that is no keyword.
  std::string name();
  // The names up to a closing parenthesis, which stays.
  std::vector<std::string> parameters();

  // A token as an error message names it.
  [[nodiscard]] static std::string show(const Token& token);
  void failAt(const Token& token, std::string_view message) { failAtLine(token.line, message); }
  void failAtLine(std::size_t line, std::string_view message);
  [[nodiscard]] bool failed() const { return error_.has_value(); }
  [[nodiscard]] const std::optional<std::string>& error() const { return error_; }

private:
  std::vector<Token> tokens_;
  std::size_t at_ = 0;
  std::string prefix_;
  std::optional<std::string> error_;
};

// The expressions: or, and, comparisons, sums, not and minus, and the primaries under them.
class ExpressionParser {
public:
  explicit ExpressionParser(ParseCursor& cursor) : cursor_(&cursor) {}

  LuaExpression expression() { return orExpression(); }
  LuaExpression primary();

private:
  static LuaExpression binary(LuaExpression::Kind kind, LuaExpression lhs, LuaExpression rhs);
  LuaExpression orExpression();
  LuaExpression andExpression();
  LuaExpression comparison();
  LuaExpression sum();
  LuaExpression unary();
  std::optional<LuaExpression> literal(LuaExpression& result);
  LuaExpression reference(LuaExpression result);
  LuaExpression table(LuaExpression result);

  ParseCursor* cursor_;
};

// A module's statements, as a block.
class Parser {
public:
  explicit Parser(std::vector<Token> tokens) : cursor_(std::move(tokens)) {}

  core::Result<LuaBlock> chunk();

private:
  [[nodiscard]] bool endsBlock() const;
  LuaBlock block();
  LuaStatement statement();
  void ifStatement(LuaStatement& result);
  void localStatement(LuaStatement& result);
  void functionStatement(LuaStatement& result);
  void callStatement(LuaStatement& result);

  ParseCursor cursor_;
  ExpressionParser expressions_{cursor_};
};

} // namespace dwe::formats::script::lua
