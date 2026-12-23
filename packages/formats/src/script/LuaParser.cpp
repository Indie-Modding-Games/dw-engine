#include "LuaParser.hpp"

#include <algorithm>
#include <format>
#include <functional>
#include <set>

namespace dwe::formats::script::lua {

namespace {

const std::set<std::string_view, std::less<>>& keywords() {
  static const std::set<std::string_view, std::less<>> words = {
      "and",      "break",  "do",   "else", "elseif", "end",  "false", "for",
      "function", "goto",   "if",   "in",   "local",  "nil",  "not",   "or",
      "repeat",   "return", "then", "true", "until",  "while"};
  return words;
}

} // namespace

// ---- the cursor

ParseCursor::ParseCursor(std::vector<Token> tokens, std::string prefix)
    : tokens_(std::move(tokens)), prefix_(std::move(prefix)) {}

const Token& ParseCursor::peek(std::size_t ahead) const {
  return tokens_[std::min(at_ + ahead, tokens_.size() - 1)];
}

const Token& ParseCursor::previous() const {
  return tokens_[at_ == 0 ? 0 : at_ - 1];
}

const Token& ParseCursor::next() {
  const Token& token = peek();
  at_ = std::min(at_ + 1, tokens_.size() - 1);
  return token;
}

bool ParseCursor::is(std::string_view text, std::size_t ahead) const {
  const Token& token = peek(ahead);
  return (token.kind == TokenKind::Symbol || token.kind == TokenKind::Name) && token.text == text;
}

bool ParseCursor::accept(std::string_view text) {
  if (is(text)) {
    next();
    return true;
  }
  return false;
}

void ParseCursor::expect(std::string_view text) {
  if (!accept(text)) {
    failAt(peek(), std::format("'{}' where '{}' goes", show(peek()), text));
  }
}

std::string ParseCursor::name() {
  const Token& token = peek();
  if (token.kind != TokenKind::Name || keywords().contains(token.text)) {
    failAt(token, std::format("'{}' where a name goes", show(token)));
    return {};
  }
  return next().text;
}

std::vector<std::string> ParseCursor::parameters() {
  std::vector<std::string> names;
  while (!failed() && !is(")")) {
    names.push_back(name());
    if (!accept(",")) {
      break;
    }
  }
  return names;
}

std::string ParseCursor::show(const Token& token) {
  switch (token.kind) {
  case TokenKind::Number:
    return std::to_string(token.number);
  case TokenKind::String:
    return "a string";
  case TokenKind::End:
    return "the end of the module";
  default:
    return token.text;
  }
}

void ParseCursor::failAtLine(std::size_t line, std::string_view message) {
  if (!error_) {
    error_ = std::format("{}{}: {}", prefix_, line, message);
  }
}

// ---- the statements

core::Result<LuaBlock> Parser::chunk() {
  LuaBlock result = block();
  if (!cursor_.failed() && cursor_.peek().kind != TokenKind::End) {
    cursor_.failAt(cursor_.peek(),
                   std::format("'{}' where a statement or the end of the module goes",
                               ParseCursor::show(cursor_.peek())));
  }
  if (cursor_.failed()) {
    return core::fail(*cursor_.error());
  }
  return result;
}

bool Parser::endsBlock() const {
  return cursor_.peek().kind == TokenKind::End || cursor_.is("end") || cursor_.is("else") ||
         cursor_.is("elseif");
}

LuaBlock Parser::block() {
  LuaBlock statements;
  while (!cursor_.failed() && !endsBlock()) {
    if (cursor_.accept(";")) {
      continue;
    }
    statements.push_back(statement());
    if (statements.back().kind == LuaStatement::Kind::Return) {
      cursor_.accept(";");
      if (!endsBlock()) {
        cursor_.failAt(cursor_.peek(), "a return that is not the last statement of its block");
      }
      break;
    }
  }
  return statements;
}

LuaStatement Parser::statement() {
  LuaStatement result;
  result.line = cursor_.peek().line;
  if (cursor_.accept("if")) {
    ifStatement(result);
  } else if (cursor_.accept("while")) {
    result.kind = LuaStatement::Kind::While;
    result.value = expressions_.expression();
    cursor_.expect("do");
    result.body = block();
    cursor_.expect("end");
  } else if (cursor_.accept("do")) {
    result.kind = LuaStatement::Kind::Do;
    result.body = block();
    cursor_.expect("end");
  } else if (cursor_.accept("break")) {
    result.kind = LuaStatement::Kind::Break;
  } else if (cursor_.accept("return")) {
    result.kind = LuaStatement::Kind::Return;
    if (!endsBlock() && !cursor_.is(";")) {
      result.value = expressions_.expression();
    }
  } else if (cursor_.accept("local")) {
    localStatement(result);
  } else if (cursor_.accept("function")) {
    functionStatement(result);
  } else if (cursor_.peek().kind == TokenKind::Name && cursor_.is("=", 1)) {
    result.kind = LuaStatement::Kind::Assign;
    result.name = cursor_.name();
    cursor_.expect("=");
    result.value = expressions_.expression();
  } else {
    callStatement(result);
  }
  return result;
}

void Parser::ifStatement(LuaStatement& result) {
  result.kind = LuaStatement::Kind::If;
  do {
    LuaClause clause{
        .line = cursor_.previous().line, .condition = expressions_.expression(), .body = {}};
    cursor_.expect("then");
    clause.body = block();
    result.clauses.push_back(std::move(clause));
  } while (!cursor_.failed() && cursor_.accept("elseif"));
  if (cursor_.accept("else")) {
    result.hasElse = true;
    result.otherwise = block();
  }
  cursor_.expect("end");
}

void Parser::localStatement(LuaStatement& result) {
  result.kind = LuaStatement::Kind::Local;
  result.name = cursor_.name();
  if (cursor_.accept("<")) {
    cursor_.name();
    cursor_.expect(">");
  }
  cursor_.expect("=");
  result.value = expressions_.expression();
}

void Parser::functionStatement(LuaStatement& result) {
  result.kind = LuaStatement::Kind::Function;
  result.name = cursor_.name();
  if (cursor_.accept(".")) {
    result.name += "." + cursor_.name();
  }
  cursor_.expect("(");
  result.parameters = cursor_.parameters();
  cursor_.expect(")");
  result.body = block();
  cursor_.expect("end");
}

void Parser::callStatement(LuaStatement& result) {
  result.kind = LuaStatement::Kind::Call;
  result.value = expressions_.primary();
  if (!cursor_.failed() && result.value->kind != LuaExpression::Kind::Call) {
    cursor_.failAt(cursor_.previous(), "an expression where a statement goes");
  }
}

} // namespace dwe::formats::script::lua
