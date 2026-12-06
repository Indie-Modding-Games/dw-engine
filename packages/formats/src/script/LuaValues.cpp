#include "LuaValues.hpp"

#include <format>
#include <utility>

namespace dwe::formats::script::lua {

void LiftErrors::fail(std::size_t line, std::string_view message) {
  if (!error) {
    error = std::format("line {}: {}", line, message);
  }
}

const LuaExpression& valueOf(const LuaStatement& statement) {
  static const LuaExpression nil = expressionOf(LuaExpression::Kind::Nil, 0);
  return statement.value ? *statement.value : nil;
}

const LuaExpression& unwrap(const LuaExpression& expression) {
  const LuaExpression* inner = &expression;
  while (inner->kind == LuaExpression::Kind::Parenthesized && !inner->operands.empty()) {
    inner = &inner->operands.front();
  }
  return *inner;
}

bool isCallOf(const LuaExpression& expression, std::string_view object) {
  return expression.kind == LuaExpression::Kind::Call && expression.object == object;
}

bool isName(const LuaExpression& expression, std::string_view name) {
  return expression.kind == LuaExpression::Kind::Name && expression.text == name;
}

bool isCancelGuard(const LuaStatement& statement) {
  if (statement.kind != LuaStatement::Kind::If || statement.clauses.size() != 1 ||
      statement.hasElse) {
    return false;
  }
  const LuaExpression& condition = unwrap(statement.clauses[0].condition);
  const LuaBlock& body = statement.clauses[0].body;
  return isCallOf(condition, StoryTable) && condition.text == CancelClosesChoiceName &&
         condition.operands.empty() && body.size() == 1 &&
         body[0].kind == LuaStatement::Kind::Return && body[0].value &&
         isName(unwrap(*body[0].value), EndedName);
}

std::optional<std::int64_t> armOf(const LuaExpression& condition, std::string_view variable) {
  const LuaExpression& test = unwrap(condition);
  if (test.kind != LuaExpression::Kind::Compare || test.text != "==" ||
      !isName(test.operands[0], variable) || test.operands[1].kind != LuaExpression::Kind::Number) {
    return std::nullopt;
  }
  return test.operands[1].number;
}

const LuaExpression* returnedSections(const LuaExpression& table) {
  const LuaExpression* sections = nullptr;
  for (std::size_t index = 0; index < table.keys.size(); ++index) {
    if (table.keys[index].name == "sections" &&
        table.operands[index].kind == LuaExpression::Kind::Table) {
      sections = &table.operands[index];
    }
  }
  return sections;
}

std::vector<Argument> argumentsOf(const std::vector<OperandField>& fields,
                                  const std::map<std::string_view, std::int32_t>& values) {
  std::vector<Argument> arguments;
  for (const OperandField& field : fields) {
    const auto value = values.find(field.name);
    arguments.push_back({.name = field.name,
                         .kind = field.kind,
                         .value = value != values.end() ? value->second : 0});
  }
  return arguments;
}

void addReference(ListingInstruction& instruction) {
  if (instruction.role != FlowRole::FileCall && instruction.role != FlowRole::FileJump) {
    return;
  }
  const auto script = instruction.argument("script");
  const auto section = instruction.argument("section");
  if (script && section) {
    instruction.reference = ScriptReference{.script = static_cast<std::uint16_t>(*script),
                                            .section = static_cast<std::uint16_t>(*section)};
  }
}

ListingInstruction instructionOf(std::string op, FlowRole role) {
  ListingInstruction instruction;
  instruction.op = std::move(op);
  instruction.role = role;
  return instruction;
}

} // namespace dwe::formats::script::lua
