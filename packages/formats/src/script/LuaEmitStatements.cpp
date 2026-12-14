#include "script/LuaEmitStatements.hpp"

#include <ScriptStoryApiNames.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <variant>

#include "script/LuaEmitConditions.hpp"

namespace dwe::formats::script::lua_emit {

void LuaEmitStatements::writeList(const StatementList& list) {
  for (std::size_t index = 0; index < list.size(); ++index) {
    const bool last = index + 1 == list.size();
    std::visit([&](const auto& node) { this->write(node, last); }, list[index].node);
  }
}

void LuaEmitStatements::block(const StatementList& list) {
  out_->indent();
  writeList(list);
  out_->outdent();
}

void LuaEmitStatements::write(const RunStatement& run, bool last) {
  for (std::size_t index = run.first; index < run.first + run.count; ++index) {
    if (index >= listing_->instructions.size()) {
      out_->setError(std::format("a run names instruction {}, past the listing", index));
      return;
    }
    instructions_.write(listing_->instructions[index], last && index + 1 == run.first + run.count);
  }
}

void LuaEmitStatements::write(const IfStatement& statement, bool /*last*/) {
  const Expression condition =
      foldCondition(*listing_, statement.condition, instructions_.name().items, *out_);
  const std::uint32_t at = statement.condition.instruction < listing_->instructions.size()
                               ? listing_->instructions[statement.condition.instruction].offset
                               : 0;
  const std::string note = replacedNote(condition);
  if (statement.whenTrue.empty() && !statement.whenFalse.empty()) {
    out_->line(std::format("if not ({}) then{}", condition.text, note), at);
    block(statement.whenFalse);
    out_->line("end");
    return;
  }
  out_->line(std::format("if {} then{}", condition.text, note), at);
  block(statement.whenTrue);
  if (!statement.whenFalse.empty()) {
    out_->line("else");
    block(statement.whenFalse);
  }
  out_->line("end");
}

void LuaEmitStatements::write(const LoopStatement& statement, bool /*last*/) {
  out_->line("while true do");
  out_->indent();
  loops_.push_back({.machine = false, .name = {}});
  writeList(statement.body);
  loops_.pop_back();
  out_->outdent();
  out_->line("end");
}

// A break leaves the innermost loop. Inside a state machine's state, which is a loop of its own
// in Lua, it leaves the machine first: the state becomes nil, and the code after the machine's
// loop breaks again.
void LuaEmitStatements::write(const BreakStatement& /*statement*/, bool /*last*/) {
  if (loops_.empty()) {
    out_->setError("a break outside every loop");
    return;
  }
  Loop& innermost = loops_.back();
  if (innermost.machine) {
    innermost.breaksOut = true;
    out_->line(innermost.name + " = nil");
  }
  out_->line("break");
}

// The local the arms of a choice test: the selection's pick or the switch's variable; nothing
// for a switch with no cases, which is written as an error.
std::optional<std::string> LuaEmitStatements::choiceValue(const ListingInstruction& instruction,
                                                          const ChoiceStatement& statement) {
  const std::uint32_t at = instruction.offset;
  if (instruction.role == FlowRole::Selection) {
    // The options are the flow's, as the arms are.
    out_->line(std::format("local choice <const> = story.{}({}, {})",
                           storyFunctionName(instruction.op), instructions_.textKey(instruction),
                           instruction.targets.size()),
               at);
    return "choice";
  }
  if (statement.arms.empty()) {
    out_->line(std::format("error({})", luaString(std::format("{} {:#06x}: a switch with no cases",
                                                              instructions_.name().source, at))),
               at);
    return std::nullopt;
  }
  // A value past the last case runs the last arm (script_interp.c: scriptInstruction10to27).
  out_->line(
      std::format("local value <const> = story.var({})", instruction.argument("pstat").value_or(0)),
      at);
  return "value";
}

void LuaEmitStatements::writeArms(const ChoiceStatement& statement, const std::string& value,
                                  bool guardsCancel) {
  const std::size_t cases = statement.arms.size();
  for (std::size_t arm = 0; arm < cases; ++arm) {
    const bool lastArm = arm + 1 == cases;
    if (arm == 0 && lastArm) {
      out_->line("do");
    } else if (arm == 0) {
      out_->line(std::format("if {} == {} then", value, arm));
    } else if (lastArm) {
      out_->line("else");
    } else {
      out_->line(std::format("elseif {} == {} then", value, arm));
    }
    out_->indent();
    if (lastArm && guardsCancel) {
      out_->line(std::string{CancelGuard});
    }
    writeList(statement.arms[arm]);
    out_->outdent();
  }
  out_->line("end");
}

void LuaEmitStatements::write(const ChoiceStatement& statement, bool /*last*/) {
  if (statement.instruction >= listing_->instructions.size()) {
    out_->setError(
        std::format("a choice names instruction {}, past the listing", statement.instruction));
    return;
  }
  const ListingInstruction& instruction = listing_->instructions[statement.instruction];
  out_->line("do");
  out_->indent();
  if (const auto value = choiceValue(instruction, statement)) {
    // A selection without its end marker: the original's cancel runs on into the code after it,
    // which is the cancel arm. With the «cancel closes the choice» improvement on, the cancel only
    // closes the choice (apps/docs/modules/game/story.md).
    const std::size_t cases = statement.arms.size();
    const bool guardsCancel = instruction.role == FlowRole::Selection &&
                              !instruction.cancelMarker && cases > 1 &&
                              cases == instruction.targets.size() + 1;
    writeArms(statement, *value, guardsCancel);
  }
  out_->outdent();
  out_->line("end");
}

void LuaEmitStatements::write(const TailCallStatement& statement, bool last) {
  if (statement.instruction >= listing_->instructions.size()) {
    out_->setError(
        std::format("a tail call names instruction {}, past the listing", statement.instruction));
    return;
  }
  const bool known = std::ranges::any_of(script_->routines, [&](const StructuredRoutine& routine) {
    return routine.instruction == statement.instruction;
  });
  if (!known) {
    out_->setError(std::format("a tail call names instruction {}, which starts no routine",
                               statement.instruction));
    return;
  }
  const std::uint32_t at = listing_->instructions[statement.instruction].offset;
  out_->finalLine(std::format("return {}()", routineName(at)), at, last);
}

void LuaEmitStatements::write(const StateMachineStatement& machine, bool /*last*/) {
  const std::string name = std::format("state{}", ++machines_);
  out_->line("do");
  out_->indent();
  out_->line(std::format("local {} = {}", name, machine.initial));
  out_->line("while true do");
  out_->indent();
  loops_.push_back({.machine = true, .name = name});
  for (std::size_t index = 0; index < machine.states.size(); ++index) {
    // The machine runs states by their place in `states`, which is what a state change names.
    out_->line(std::format("{}if {} == {} then", index == 0 ? "" : "else", name, index));
    block(machine.states[index].body);
  }
  if (!machine.states.empty()) {
    out_->line("end");
  }
  const bool breaksOut = loops_.back().breaksOut;
  loops_.pop_back();
  out_->outdent();
  out_->line("end");
  if (breaksOut) {
    out_->line(std::format("if {} == nil then", name));
    out_->indent();
    write(BreakStatement{}, true);
    out_->outdent();
    out_->line("end");
  }
  out_->outdent();
  out_->line("end");
  --machines_;
}

void LuaEmitStatements::write(const SetStateStatement& statement, bool /*last*/) {
  if (loops_.empty() || !loops_.back().machine) {
    out_->setError("a state change outside a state machine");
    return;
  }
  out_->line(std::format("{} = {}", loops_.back().name, statement.state));
}

} // namespace dwe::formats::script::lua_emit
