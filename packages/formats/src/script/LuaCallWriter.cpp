#include "LuaCallWriter.hpp"

#include <algorithm>
#include <format>
#include <iterator>
#include <optional>
#include <utility>

#include "LuaConditionSplitter.hpp"

namespace dwe::formats::script::lua {

namespace {

using Kind = LuaExpression::Kind;

// Past these, a function calls itself with a new value each time.
constexpr std::size_t MaxWrittenCalls = 512;
// More options than any choice window has.
constexpr std::int64_t MaxChoiceOptions = 64;

bool isLiteral(const LuaExpression& value) {
  return value.kind == Kind::Number || value.kind == Kind::String || value.kind == Kind::True ||
         value.kind == Kind::False || value.kind == Kind::Nil;
}

bool isFalse(const LuaExpression& value) {
  return value.kind == Kind::False || value.kind == Kind::Nil;
}

LuaStatement statementOf(LuaStatement::Kind kind, std::size_t line) {
  LuaStatement result;
  result.kind = kind;
  result.line = line;
  return result;
}

LuaExpression numberOf(std::int64_t number, std::size_t line) {
  LuaExpression result = expressionOf(Kind::Number, line);
  result.number = number;
  return result;
}

// What a call may give a parameter: a literal, or one of story's own names (PLAYER).
std::optional<std::string> shown(const LuaExpression& value) {
  switch (value.kind) {
  case Kind::Number:
    return std::to_string(value.number);
  case Kind::String:
    return std::format("{:?}", value.text);
  case Kind::Name:
    return std::ranges::contains(StoryConstants, value.text) ? std::optional{value.text}
                                                             : std::nullopt;
  case Kind::True:
    return "true";
  case Kind::False:
    return "false";
  case Kind::Nil:
    return "nil";
  default:
    return std::nullopt;
  }
}

std::optional<bool> literalCompare(const LuaExpression& compare) {
  const LuaExpression& lhs = compare.operands[0];
  const LuaExpression& rhs = compare.operands[1];
  if (!isLiteral(lhs) || !isLiteral(rhs)) {
    return std::nullopt;
  }
  if (compare.text == "==" || compare.text == "~=") {
    const bool same = lhs.kind == rhs.kind && lhs.number == rhs.number && lhs.text == rhs.text;
    return same == (compare.text == "==");
  }
  if (lhs.kind != Kind::Number || rhs.kind != Kind::Number) {
    return std::nullopt;
  }
  if (compare.text == ">=") {
    return lhs.number >= rhs.number;
  }
  if (compare.text == "<=") {
    return lhs.number <= rhs.number;
  }
  return compare.text == ">" ? lhs.number > rhs.number : lhs.number < rhs.number;
}

// The value of an expression whose operands settle it, or the expression.
LuaExpression settled(LuaExpression source) {
  if (source.operands.empty()) {
    return source;
  }
  const LuaExpression& first = source.operands.front();
  std::optional<bool> truth;
  switch (source.kind) {
  case Kind::Parenthesized:
    return isLiteral(first) ? LuaExpression{first} : source;
  case Kind::Negate:
    return first.kind == Kind::Number ? numberOf(-first.number, source.line) : source;
  case Kind::And:
    return isLiteral(first) ? LuaExpression{source.operands[isFalse(first) ? 0 : 1]} : source;
  case Kind::Or:
    return isLiteral(first) ? LuaExpression{source.operands[isFalse(first) ? 1 : 0]} : source;
  case Kind::Not:
    truth = isLiteral(first) ? std::optional{isFalse(first)} : std::nullopt;
    break;
  case Kind::Compare:
    truth = literalCompare(source);
    break;
  default:
    break;
  }
  return truth ? expressionOf(*truth ? Kind::True : Kind::False, source.line) : source;
}

// The sum of two known numbers of a script's size, or the expression.
LuaExpression summed(LuaExpression source) {
  const LuaExpression& lhs = unwrap(source.operands[0]);
  const LuaExpression& rhs = unwrap(source.operands[1]);
  const bool known = lhs.kind == Kind::Number && rhs.kind == Kind::Number &&
                     std::in_range<std::int32_t>(lhs.number) &&
                     std::in_range<std::int32_t>(rhs.number);
  return known ? numberOf(lhs.number + rhs.number, source.line) : source;
}

bool startsChoice(const LuaStatement& statement) {
  const LuaExpression& value = valueOf(statement);
  return statement.kind == LuaStatement::Kind::Local && isCallOf(value, StoryTable) &&
         (value.text == "set_selection" || value.text == "var");
}

bool names(const LuaExpression& expression, std::string_view variable) {
  return isName(expression, variable) ||
         std::ranges::any_of(expression.operands, [variable](const LuaExpression& operand) {
           return names(operand, variable);
         });
}

bool names(const LuaBlock& statements, std::string_view variable);

bool names(const LuaStatement& statement, std::string_view variable) {
  return names(valueOf(statement), variable) || names(statement.body, variable) ||
         names(statement.otherwise, variable) ||
         std::ranges::any_of(statement.clauses, [variable](const LuaClause& clause) {
           return names(clause.condition, variable) || names(clause.body, variable);
         });
}

bool declares(const LuaStatement& statement, std::string_view variable) {
  return statement.kind == LuaStatement::Kind::Local && statement.name == variable;
}

// How many of the statements reach the last one that reads the variable, up to a new local of its
// name.
std::size_t reachOf(std::span<const LuaStatement> statements, std::string_view variable) {
  std::size_t reach = 0;
  for (std::size_t index = 0; index < statements.size(); ++index) {
    if (names(statements[index], variable)) {
      reach = index + 1;
    }
    if (declares(statements[index], variable)) {
      break;
    }
  }
  return reach;
}

bool names(const LuaBlock& statements, std::string_view variable) {
  return reachOf(statements, variable) > 0;
}

// The choice at the start of the statements: its local, the if after it and, of an option, what
// follows up to the last statement that still tests it.
std::span<const LuaStatement> choiceOf(std::span<const LuaStatement> statements) {
  const LuaStatement& local = statements.front();
  const bool option = valueOf(local).text == "set_selection";
  return statements.first(2 + (option ? reachOf(statements.subspan(2), local.name) : 0));
}

// Whether nothing runs after the statement, a branch that a value settled.
bool ends(const LuaStatement& statement) {
  return statement.kind == LuaStatement::Kind::Return ||
         (statement.kind == LuaStatement::Kind::Do && !statement.body.empty() &&
          ends(statement.body.back()));
}

// Whether the n-th clause tests variable == n, as the emitter writes a choice.
bool armsInOrder(const LuaStatement& arms, std::string_view variable) {
  for (std::size_t index = 0; index < arms.clauses.size(); ++index) {
    if (armOf(arms.clauses[index].condition, variable) != static_cast<std::int64_t>(index)) {
      return false;
    }
  }
  return true;
}

LuaExpression armTest(std::string_view variable, std::int64_t value, std::size_t line) {
  LuaExpression name = expressionOf(Kind::Name, line);
  name.text = variable;
  LuaExpression result = expressionOf(Kind::Compare, line);
  result.text = "==";
  result.operands = {std::move(name), numberOf(value, line)};
  return result;
}

} // namespace

void CallWriter::write(LuaBlock& chunk) {
  const auto withParameters =
      std::ranges::stable_partition(chunk, [](const LuaStatement& statement) {
        return statement.kind != LuaStatement::Kind::Function || statement.parameters.empty();
      });
  for (LuaStatement& function : withParameters) {
    if (functions_.contains(function.name)) {
      errors_->fail(function.line, std::format("{} is defined twice", function.name));
    }
    std::string name = function.name;
    functions_.insert_or_assign(std::move(name), std::move(function));
  }
  chunk.erase(withParameters.begin(), withParameters.end());
  for (LuaStatement& statement : chunk) {
    if (statement.kind == LuaStatement::Kind::Function) {
      statement.body = block(statement.body, {});
    }
  }
  LuaBlock written;
  while (!pending_.empty() && !errors_->failed()) {
    PendingCall next = std::move(pending_.back());
    pending_.pop_back();
    LuaStatement function = statementOf(LuaStatement::Kind::Function, next.function->line);
    function.name = std::move(next.name);
    function.body = block(next.function->body, std::move(next.values));
    written.push_back(std::move(function));
  }
  // The returned table stays the last statement.
  chunk.insert(chunk.empty() ? chunk.end() : std::prev(chunk.end()),
               std::make_move_iterator(written.begin()), std::make_move_iterator(written.end()));
}

LuaBlock CallWriter::block(const LuaBlock& statements, Values values) {
  LuaBlock out;
  for (std::size_t index = 0; index < statements.size() && !errors_->failed(); ++index) {
    const LuaStatement& current = statements[index];
    if (startsChoice(current) && index + 1 < statements.size() &&
        statements[index + 1].kind == LuaStatement::Kind::If) {
      const auto whole = choiceOf(std::span{statements}.subspan(index));
      out.push_back(choice(whole, values));
      index += whole.size() - 1;
    } else {
      statement(current, values, out);
      if (current.kind == LuaStatement::Kind::If && !out.empty() && ends(out.back())) {
        break;
      }
    }
    if (current.kind == LuaStatement::Kind::Local) {
      values.erase(current.name);
    }
  }
  return out;
}

void CallWriter::statement(const LuaStatement& source, const Values& values, LuaBlock& out) {
  if (source.kind == LuaStatement::Kind::If) {
    ifStatement(source, values, out);
    return;
  }
  LuaStatement result = source;
  if (source.value) {
    result.value = expression(*source.value, values);
  }
  result.body = block(source.body, values);
  out.push_back(std::move(result));
}

// An if without the clauses that a value rules out; one it makes true is the else.
void CallWriter::ifStatement(const LuaStatement& source, const Values& values, LuaBlock& out) {
  LuaStatement result = source;
  result.clauses.clear();
  const LuaBlock* otherwise = &source.otherwise;
  for (const LuaClause& clause : source.clauses) {
    const std::size_t before = placed_;
    LuaExpression condition = expression(clause.condition, values);
    const bool known = placed_ != before && isLiteral(condition);
    if (known && isFalse(condition)) {
      continue;
    }
    if (known) {
      result.hasElse = true;
      otherwise = &clause.body;
      break;
    }
    result.clauses.push_back({.line = clause.line,
                              .condition = std::move(condition),
                              .body = block(clause.body, values)});
  }
  result.otherwise = block(*otherwise, values);
  if (!result.clauses.empty()) {
    out.push_back(withChainedConditions(std::move(result), *errors_));
  } else if (result.hasElse) {
    out.push_back(statementOf(LuaStatement::Kind::Do, source.line));
    out.back().body = std::move(result.otherwise);
  }
}

// A choice and what tests it as the do block the emitter writes, with an arm per option when the
// first if tests the option in another way (level >= 1) or is not the only one.
LuaStatement CallWriter::choice(std::span<const LuaStatement> statements, const Values& values) {
  const LuaStatement& local = statements[0];
  const LuaStatement& arms = statements[1];
  LuaStatement start = local;
  start.value = expression(valueOf(local), values);
  Values outside = values;
  outside.erase(local.name);
  LuaStatement result = statementOf(LuaStatement::Kind::Do, local.line);
  const LuaExpression& value = *start.value;
  const bool counted = value.text == "set_selection" && value.operands.size() == 2 &&
                       value.operands[1].kind == Kind::Number && value.operands[1].number >= 0 &&
                       value.operands[1].number <= MaxChoiceOptions;
  if (counted && (statements.size() > 2 || !armsInOrder(arms, local.name))) {
    LuaStatement split =
        armsByValue(statements.subspan(1), local.name, value.operands[1].number, outside);
    result.body = {std::move(start), std::move(split)};
    return result;
  }
  LuaStatement kept = arms;
  for (std::size_t index = 0; index < kept.clauses.size(); ++index) {
    Values inside = outside;
    inside.insert_or_assign(local.name,
                            numberOf(static_cast<std::int64_t>(index), arms.clauses[index].line));
    kept.clauses[index].body = block(arms.clauses[index].body, std::move(inside));
  }
  kept.otherwise = block(arms.otherwise, outside);
  result.body = {std::move(start), std::move(kept)};
  return result;
}

// An arm for each option from 0, and the cancel (the count itself) as the else.
LuaStatement CallWriter::armsByValue(std::span<const LuaStatement> arms, std::string_view variable,
                                     std::int64_t count, const Values& values) {
  const std::size_t line = arms.front().line;
  const LuaBlock statements{arms.begin(), arms.end()};
  LuaStatement result = statementOf(LuaStatement::Kind::If, line);
  for (std::int64_t option = 0; option <= count; ++option) {
    Values inside = values;
    inside.insert_or_assign(std::string{variable}, numberOf(option, line));
    LuaBlock body = block(statements, std::move(inside));
    if (option < count) {
      result.clauses.push_back(
          {.line = line, .condition = armTest(variable, option, line), .body = std::move(body)});
    } else {
      result.hasElse = true;
      result.otherwise = std::move(body);
    }
  }
  return result;
}

LuaExpression CallWriter::expression(const LuaExpression& source, const Values& values) {
  if (source.kind == Kind::Name) {
    const auto found = values.find(source.text);
    if (found == values.end()) {
      return source;
    }
    ++placed_;
    LuaExpression value = found->second;
    value.line = source.line;
    return value;
  }
  const std::size_t before = placed_;
  LuaExpression result = source;
  for (LuaExpression& operand : result.operands) {
    operand = expression(operand, values);
  }
  if (result.kind == Kind::Add) {
    return summed(std::move(result));
  }
  if (isCallOf(result, RoutinesTable)) {
    call(result);
    return result;
  }
  return placed_ != before ? settled(std::move(result)) : result;
}

// A call of a function with parameters: of the one written for its values, named after them.
void CallWriter::call(LuaExpression& call) {
  const auto found = functions_.find(std::format("{}.{}", RoutinesTable, call.text));
  if (found == functions_.end()) {
    return;
  }
  const LuaStatement& function = found->second;
  if (call.operands.size() != function.parameters.size()) {
    errors_->fail(call.line, std::format("{} takes {} values, not {}", function.name,
                                         function.parameters.size(), call.operands.size()));
    return;
  }
  Values values;
  std::string list;
  for (std::size_t index = 0; index < call.operands.size(); ++index) {
    const auto text = shown(call.operands[index]);
    if (!text) {
      errors_->fail(call.line,
                    std::format("value {} of {} is not known before the script runs: give it a "
                                "number, a text or an option of a choice",
                                index + 1, function.name));
      return;
    }
    list += (index == 0 ? "" : ", ") + *text;
    values.insert_or_assign(function.parameters[index], call.operands[index]);
  }
  call.text = std::format("{}({})", call.text, list);
  call.operands.clear();
  if (!written_.insert(call.text).second) {
    return;
  }
  if (written_.size() > MaxWrittenCalls) {
    errors_->fail(call.line,
                  std::format("{} is called with too many different values", function.name));
    return;
  }
  pending_.push_back({.name = std::format("{}.{}", RoutinesTable, call.text),
                      .function = &function,
                      .values = std::move(values)});
}

} // namespace dwe::formats::script::lua
