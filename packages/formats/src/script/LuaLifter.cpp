#include "LuaLifter.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <set>
#include <utility>

namespace dwe::formats::script::lua {

const Function* functionNamed(std::span<const Function> functions, std::string_view name) {
  const auto found = std::ranges::find(functions, name, &Function::name);
  return found != functions.end() ? &*found : nullptr;
}

core::Result<LuaListing> Lifter::lift() {
  const LuaStatement* returned = readTop();
  if (returned == nullptr || valueOf(*returned).kind != LuaExpression::Kind::Table) {
    errors_.fail(returned != nullptr ? returned->line : 0,
                 "the module does not return { script = <id>, sections = { ... } }");
  }
  if (errors_.failed()) {
    return core::fail(*errors_.error);
  }
  for (Function& function : functions_) {
    function.entry = builder_.placeEntry(function.name, function.statement->line);
  }
  LuaListing result;
  StatementLifter statements{functions_, builder_, errors_, species_};
  for (const Function& function : functions_) {
    StructuredRoutine routine{.kind = RoutineKind::Subroutine,
                              .section = 0,
                              .instruction = function.entry,
                              .body = {},
                              .fallback = std::nullopt};
    statements.liftBlock(function.statement->body, routine.body);
    result.structured.routines.push_back(std::move(routine));
  }
  readReturnedTable(valueOf(*returned), result);
  builder_.checkAllLinesUsed();
  if (errors_.failed()) {
    return core::fail(*errors_.error);
  }
  builder_.finish(result);
  result.offsets = lines_ != nullptr;
  return result;
}

// The top of the module: its locals, the functions of routines and the returned table, which it
// returns.
const LuaStatement* Lifter::readTop() {
  const LuaStatement* returned = nullptr;
  for (const LuaStatement& statement : *chunk_) {
    switch (statement.kind) {
    case LuaStatement::Kind::Local:
      break; // story, ENDED, PLAYER, PARTNER and the routines table
    case LuaStatement::Kind::Function: {
      if (!statement.name.starts_with(std::string{RoutinesTable} + ".")) {
        errors_.fail(statement.line, "a function that is not one of the routines table");
        break;
      }
      const std::string name = statement.name.substr(RoutinesTable.size() + 1);
      if (functionNamed(functions_, name) != nullptr) {
        errors_.fail(statement.line, std::format("routines.{} is defined twice", name));
      }
      functions_.push_back({.name = name, .statement = &statement, .entry = 0});
      break;
    }
    case LuaStatement::Kind::Return:
      returned = &statement;
      break;
    default:
      errors_.fail(statement.line, "only locals, the functions of routines and the returned "
                                   "table go at the top of a module");
      break;
    }
  }
  return returned;
}

void Lifter::readReturnedTable(const LuaExpression& table, LuaListing& result) {
  std::optional<std::int64_t> script;
  for (std::size_t index = 0; index < table.keys.size(); ++index) {
    if (table.keys[index].name == "script" &&
        table.operands[index].kind == LuaExpression::Kind::Number) {
      script = table.operands[index].number;
    }
  }
  const LuaExpression* sections = returnedSections(table);
  if (!script || !std::in_range<std::uint16_t>(*script) || sections == nullptr) {
    errors_.fail(table.line, "the module does not return { script = <id>, sections = { ... } }");
    return;
  }
  result.script = static_cast<std::uint16_t>(*script);
  std::set<std::int64_t> ids;
  for (std::size_t index = 0; index < sections->keys.size(); ++index) {
    const auto id = sections->keys[index].index;
    const LuaExpression& value = sections->operands[index];
    if (!id || !std::in_range<std::uint16_t>(*id) || value.kind != LuaExpression::Kind::Field ||
        value.object != RoutinesTable) {
      errors_.fail(value.line, "a section that is not [<id>] = routines.<name>");
      return;
    }
    if (!ids.insert(*id).second) {
      errors_.fail(value.line, std::format("section {:#06x} is in the table twice", *id));
      return;
    }
    const Function* function = functionNamed(functions_, value.text);
    if (function == nullptr) {
      errors_.fail(value.line, std::format("routines.{} is not defined in the module", value.text));
      return;
    }
    StructuredRoutine& structured =
        result.structured.routines[static_cast<std::size_t>(function - functions_.data())];
    if (structured.kind != RoutineKind::Section) {
      structured.kind = RoutineKind::Section;
      structured.section = static_cast<std::uint16_t>(*id);
    }
    result.listing.sections.push_back(
        {.id = static_cast<std::uint16_t>(*id), .entry = builder_.offsetAt(function->entry)});
  }
}

} // namespace dwe::formats::script::lua
