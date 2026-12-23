#include "LuaConditionSplitter.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <utility>

namespace dwe::formats::script::lua {

namespace {

using Kind = LuaExpression::Kind;

// Each split copies a branch: past these statements, the condition is no script's.
constexpr std::size_t MaxStatements = 4096;

std::size_t sizeOf(const LuaBlock& block) {
  std::size_t size = 0;
  for (const LuaStatement& statement : block) {
    size += 1 + sizeOf(statement.body) + sizeOf(statement.otherwise);
    for (const LuaClause& clause : statement.clauses) {
      size += sizeOf(clause.body);
    }
  }
  return size;
}

bool joins(const LuaExpression& expression) {
  return expression.kind == Kind::And || expression.kind == Kind::Or;
}

const LuaExpression& withoutNots(const LuaExpression& expression) {
  const LuaExpression* read = &unwrap(expression);
  while (read->kind == Kind::Not) {
    read = &unwrap(read->operands.front());
  }
  return *read;
}

bool isTest(const LuaExpression& expression) {
  return !joins(withoutNots(expression));
}

// What StoryCalls::flatten writes as one IF.
bool isChain(const LuaExpression& expression) {
  const LuaExpression& inner = unwrap(expression);
  if (!joins(inner)) {
    return isTest(inner);
  }
  const LuaExpression& lhs = inner.operands[0];
  const LuaExpression& rhs = inner.operands[1];
  return isTest(rhs) ? isChain(lhs) : isTest(lhs) && isChain(rhs);
}

// A clause's condition: a chain, or not (<chain>), which the lifter swaps the arms of.
bool isClauseCondition(const LuaExpression& condition) {
  return isChain(condition) || (condition.kind == Kind::Not && isChain(condition.operands.front()));
}

class Splitter {
public:
  Splitter(std::size_t line, LiftErrors& errors) : line_(line), errors_(&errors) {}

  LuaBlock split(const LuaExpression& condition, const LuaBlock& whenTrue,
                 const LuaBlock& whenFalse) {
    if (errors_->failed()) {
      return {};
    }
    if (isClauseCondition(condition)) {
      return {test(condition, whenTrue, whenFalse)};
    }
    if (sizeOf(whenTrue) + sizeOf(whenFalse) > MaxStatements) {
      errors_->fail(line_, "a condition with too many groups of tests: split it into nested ifs");
      return {};
    }
    const LuaExpression& inner = unwrap(condition);
    if (inner.kind == Kind::Not) {
      return split(inner.operands.front(), whenFalse, whenTrue);
    }
    const LuaExpression& lhs = inner.operands[0];
    const LuaExpression& rhs = inner.operands[1];
    return inner.kind == Kind::And ? split(lhs, split(rhs, whenTrue, whenFalse), whenFalse)
                                   : split(lhs, whenTrue, split(rhs, whenTrue, whenFalse));
  }

private:
  [[nodiscard]] LuaStatement test(const LuaExpression& condition, const LuaBlock& whenTrue,
                                  const LuaBlock& whenFalse) const {
    LuaStatement result;
    result.kind = LuaStatement::Kind::If;
    result.line = line_;
    result.clauses.push_back({.line = line_, .condition = condition, .body = whenTrue});
    result.hasElse = !whenFalse.empty();
    result.otherwise = whenFalse;
    return result;
  }

  std::size_t line_;
  LiftErrors* errors_;
};

} // namespace

LuaStatement withChainedConditions(LuaStatement statement, LiftErrors& errors) {
  const auto found = std::ranges::find_if_not(statement.clauses, [](const LuaClause& clause) {
    return isClauseCondition(clause.condition);
  });
  if (found == statement.clauses.end()) {
    return statement;
  }
  const LuaClause clause = std::move(*found);
  LuaBlock otherwise = std::move(statement.otherwise);
  if (const auto next = std::next(found); next != statement.clauses.end()) {
    LuaStatement rest;
    rest.kind = LuaStatement::Kind::If;
    rest.line = next->line;
    rest.clauses.assign(std::make_move_iterator(next),
                        std::make_move_iterator(statement.clauses.end()));
    rest.hasElse = statement.hasElse;
    rest.otherwise = std::move(otherwise);
    otherwise.clear();
    otherwise.push_back(withChainedConditions(std::move(rest), errors));
  }
  LuaBlock split = Splitter{clause.line, errors}.split(clause.condition, clause.body, otherwise);
  statement.clauses.erase(found, statement.clauses.end());
  if (statement.clauses.empty()) {
    return split.empty() ? statement : std::move(split.front());
  }
  statement.hasElse = true;
  statement.otherwise = std::move(split);
  return statement;
}

} // namespace dwe::formats::script::lua
