#include <algorithm>
#include <format>
#include <utility>

#include "LuaLifter.hpp"

namespace dwe::formats::script::lua {

void StatementLifter::liftBlock(const LuaBlock& block, StatementList& out) {
  for (const LuaStatement& statement : block) {
    if (errors_->failed()) {
      return;
    }
    liftStatement(statement, out);
  }
}

void StatementLifter::run(std::size_t line, ListingInstruction instruction, StatementList& out) {
  const std::size_t id = builder_->place(line, std::move(instruction));
  out.push_back({RunStatement{.first = id, .count = 1}});
}

// The entry of routines.<name>, called on a line.
std::optional<std::size_t> StatementLifter::routineEntry(const LuaExpression& call) {
  const Function* function = functionNamed(functions_, call.text);
  if (function == nullptr) {
    errors_->fail(call.line, std::format("routines.{} is not defined in the module", call.text));
    return std::nullopt;
  }
  if (!call.operands.empty()) {
    errors_->fail(call.line, std::format("routines.{} is called with operands", call.text));
  }
  return function->entry;
}

void StatementLifter::liftStatement(const LuaStatement& statement, StatementList& out) {
  switch (statement.kind) {
  case LuaStatement::Kind::Call:
    liftCall(statement, out);
    return;
  case LuaStatement::Kind::If:
    liftIf(statement, out);
    return;
  case LuaStatement::Kind::While: {
    if (valueOf(statement).kind != LuaExpression::Kind::True) {
      errors_->fail(statement.line, "a loop that is not while true do: leave it with break");
      return;
    }
    LoopStatement loop;
    liftBlock(statement.body, loop.body);
    out.push_back({std::move(loop)});
    return;
  }
  case LuaStatement::Kind::Do:
    liftDo(statement, out);
    return;
  case LuaStatement::Kind::Break:
    out.push_back({BreakStatement{}});
    return;
  case LuaStatement::Kind::Return:
    liftReturn(statement, out);
    return;
  case LuaStatement::Kind::Assign:
    liftAssign(statement, out);
    return;
  case LuaStatement::Kind::Local:
    errors_->fail(statement.line,
                  "a local that does not start a choice or a state machine in a do block");
    return;
  case LuaStatement::Kind::Function:
    errors_->fail(statement.line, "a function inside a function");
    return;
  }
}

// The state of a state machine being read: the next state, or nil when it is left.
void StatementLifter::liftAssign(const LuaStatement& statement, StatementList& out) {
  if (std::ranges::contains(machines_, statement.name)) {
    if (valueOf(statement).kind == LuaExpression::Kind::Number) {
      out.push_back(
          {SetStateStatement{.state = static_cast<std::size_t>(valueOf(statement).number)}});
      return;
    }
    if (valueOf(statement).kind == LuaExpression::Kind::Nil) {
      return; // leaving the machine: the break that follows is the statement
    }
  }
  errors_->fail(statement.line, "an assignment that is not the state of a state machine");
}

// A call statement: an op of the story API, a routine of the module (a jump_and_link whose end of
// section the caller does not pass on) or error(), which stops the section.
void StatementLifter::liftCall(const LuaStatement& statement, StatementList& out) {
  const LuaExpression& call = valueOf(statement);
  if (isCallOf(call, StoryTable)) {
    if (calls_.isRecruitMark(call)) {
      return;
    }
    auto instruction = calls_.instruction(call);
    if (!instruction) {
      return;
    }
    switch (instruction->role) {
    case FlowRole::Plain:
    case FlowRole::LoadScript:
    case FlowRole::FileCall:
    case FlowRole::FileJump:
    case FlowRole::MapChange:
    case FlowRole::EndSection:
    case FlowRole::EndScript:
      run(statement.line, std::move(*instruction), out);
      return;
    default:
      errors_->fail(statement.line, std::format("story.{} moves the flow: write it as Lua (if, "
                                                "while, return)",
                                                call.text));
      return;
    }
  }
  if (isCallOf(call, RoutinesTable)) {
    liftRoutineCall(statement.line, call, out);
    return;
  }
  if (call.object.empty() && call.text == "error") {
    run(statement.line, instructionOf("error", FlowRole::Data), out);
    return;
  }
  errors_->fail(statement.line, "a call of something that is not the story API nor a routine");
}

void StatementLifter::liftRoutineCall(std::size_t line, const LuaExpression& call,
                                      StatementList& out) {
  const auto entry = routineEntry(call);
  if (!entry) {
    return;
  }
  ListingInstruction instruction = instructionOf("jump_and_link", FlowRole::Call);
  instruction.targets = {builder_->offsetAt(*entry)};
  run(line, std::move(instruction), out);
}

void StatementLifter::liftReturn(const LuaStatement& statement, StatementList& out) {
  if (!statement.value) {
    run(statement.line, instructionOf("jump_return", FlowRole::Return), out);
    return;
  }
  const LuaExpression& value = valueOf(statement);
  if (isName(value, EndedName)) {
    run(statement.line, instructionOf("end_section", FlowRole::EndSection), out);
    return;
  }
  if (isCallOf(value, RoutinesTable)) {
    if (const auto entry = routineEntry(value)) {
      // The emitter puts the routine's offset on the line of a jump to it.
      builder_->checkJump(statement.line, *entry, value.text);
      out.push_back({TailCallStatement{.instruction = *entry}});
    }
    return;
  }
  if (isCallOf(value, StoryTable)) {
    auto instruction = calls_.instruction(value);
    if (!instruction) {
      return;
    }
    if (instruction->role != FlowRole::FileJump && instruction->role != FlowRole::MapChange) {
      errors_->fail(statement.line, std::format("story.{} does not end the section: call it, "
                                                "then return",
                                                value.text));
      return;
    }
    run(statement.line, std::move(*instruction), out);
    return;
  }
  errors_->fail(statement.line, "a return of something else than nothing, ENDED, a routine or "
                                "story.jump_to_file, story.warp_to or story.teleport");
}

} // namespace dwe::formats::script::lua
