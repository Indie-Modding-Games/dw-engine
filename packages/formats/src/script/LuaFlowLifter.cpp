#include <algorithm>
#include <format>
#include <iterator>
#include <utility>

#include "LuaLifter.hpp"

// The statements that shape the flow: ifs, do blocks, choices and state machines.
namespace dwe::formats::script::lua {

namespace {

// if <call> == ENDED then return ENDED end: the call, which the emitter writes for a routine or
// jump_to_file_and_link.
const LuaExpression* endedCheckCall(const LuaStatement& statement) {
  if (statement.clauses.size() != 1 || statement.hasElse) {
    return nullptr;
  }
  const LuaExpression& condition = unwrap(statement.clauses[0].condition);
  const LuaBlock& body = statement.clauses[0].body;
  const bool check = condition.kind == LuaExpression::Kind::Compare && condition.text == "==" &&
                     isName(condition.operands[1], EndedName) && body.size() == 1 &&
                     body[0].kind == LuaStatement::Kind::Return && body[0].value &&
                     isName(valueOf(body[0]), EndedName);
  return check ? &condition.operands[0] : nullptr;
}

// The SET_SELECTION of story.set_selection(key, count), or the SWITCH of story.var(n) with an arm
// per block.
std::optional<ListingInstruction> choiceInstruction(const LuaStatement& local, std::size_t arms,
                                                    LiftErrors& errors) {
  const LuaExpression& value = valueOf(local);
  if (value.text == "set_selection") {
    if (value.operands.size() != 2 || value.operands[0].kind != LuaExpression::Kind::String ||
        value.operands[1].kind != LuaExpression::Kind::Number) {
      errors.fail(local.line, "story.set_selection takes a text key and how many options it has");
      return std::nullopt;
    }
    ListingInstruction instruction = instructionOf("set_selection", FlowRole::Selection);
    instruction.targets.resize(
        static_cast<std::size_t>(std::max<std::int64_t>(value.operands[1].number, 0)));
    instruction.text = value.operands[0].text;
    return instruction;
  }
  if (value.operands.size() != 1 || value.operands[0].kind != LuaExpression::Kind::Number) {
    errors.fail(local.line, "story.var takes one number");
    return std::nullopt;
  }
  const auto opcode = opcodeNamed("switch");
  ListingInstruction instruction = instructionOf("switch", FlowRole::Switch);
  instruction.targets.resize(arms);
  instruction.arguments =
      argumentsOf(opcode ? opcodeOperands(*opcode) : std::vector<OperandField>{},
                  {{"pstat", static_cast<std::int32_t>(value.operands[0].number)}});
  return instruction;
}

// The if after a state machine's loop that passes on its end: if stateN == nil then ... end.
bool propagatesEnd(const LuaStatement& statement, std::string_view variable) {
  if (statement.kind != LuaStatement::Kind::If || statement.clauses.size() != 1) {
    return false;
  }
  const LuaExpression& condition = unwrap(statement.clauses[0].condition);
  return condition.kind == LuaExpression::Kind::Compare &&
         isName(condition.operands[0], variable) &&
         condition.operands[1].kind == LuaExpression::Kind::Nil;
}

} // namespace

void StatementLifter::liftIf(const LuaStatement& statement, StatementList& out) {
  if (const LuaExpression* call = endedCheckCall(statement)) {
    if (isCallOf(*call, RoutinesTable)) {
      liftRoutineCall(statement.line, *call, out);
      return;
    }
    if (isCallOf(*call, StoryTable)) {
      auto instruction = calls_.instruction(*call);
      if (instruction && instruction->role != FlowRole::FileCall) {
        errors_->fail(statement.line,
                      std::format("story.{} is no call of another script's section", call->text));
      } else if (instruction) {
        run(statement.line, std::move(*instruction), out);
      }
      return;
    }
  }
  out.push_back({liftClause(statement, 0)});
}

// The IF of a clause; its false arm is the next elseif, or the else.
IfStatement StatementLifter::liftClause(const LuaStatement& statement, std::size_t index) {
  const LuaClause& clause = statement.clauses[index];
  // if not (<condition>) then: the emitter's IF with only a false arm.
  const LuaExpression* condition = &clause.condition;
  bool swapped = false;
  if (condition->kind == LuaExpression::Kind::Not &&
      condition->operands.front().kind == LuaExpression::Kind::Parenthesized) {
    condition = &condition->operands.front().operands.front();
    swapped = true;
  }
  std::vector<Condition> entries;
  calls_.flatten(*condition, Combine::Replace, entries);
  const std::size_t count = entries.size();
  ListingInstruction instruction = instructionOf("if", FlowRole::If);
  instruction.conditions = std::move(entries);
  const std::size_t id = builder_->place(clause.line, std::move(instruction));
  IfStatement result{
      .condition = {.instruction = id, .entry = count}, .whenTrue = {}, .whenFalse = {}};
  liftBlock(clause.body, result.whenTrue);
  if (index + 1 < statement.clauses.size()) {
    result.whenFalse.push_back({liftClause(statement, index + 1)});
  } else if (statement.hasElse) {
    liftBlock(statement.otherwise, result.whenFalse);
  }
  if (swapped) {
    std::swap(result.whenTrue, result.whenFalse);
  }
  return result;
}

// A do block: a choice, a state machine, or statements in a block of their own.
void StatementLifter::liftDo(const LuaStatement& statement, StatementList& out) {
  const LuaBlock& body = statement.body;
  if (body.empty() || body.front().kind != LuaStatement::Kind::Local) {
    liftBlock(body, out);
    return;
  }
  const LuaStatement& local = body.front();
  const LuaExpression& value = valueOf(local);
  if (isCallOf(value, StoryTable) && (value.text == "set_selection" || value.text == "var")) {
    liftChoice(statement, out);
    return;
  }
  if (value.kind == LuaExpression::Kind::Number && body.size() >= 2 &&
      body[1].kind == LuaStatement::Kind::While) {
    liftMachine(statement, out);
    return;
  }
  errors_->fail(local.line,
                "a local that does not start a choice or a state machine in a do block");
}

// do local choice <const> = story.set_selection(key, count) (or story.var(n) for a SWITCH)
// followed by its arms: if choice == 0 then ... elseif choice == 1 then ... else ... end, or one
// arm in a do block.
void StatementLifter::liftChoice(const LuaStatement& statement, StatementList& out) {
  const LuaStatement& local = statement.body.front();
  if (statement.body.size() != 2) {
    errors_->fail(local.line, "a choice is its local and one if chain (or do block) with its arms");
    return;
  }
  const LuaStatement& arms = statement.body[1];
  std::vector<const LuaBlock*> blocks;
  const LuaBlock empty;
  if (arms.kind == LuaStatement::Kind::Do) {
    blocks.push_back(&arms.body);
  } else if (arms.kind == LuaStatement::Kind::If) {
    for (std::size_t index = 0; index < arms.clauses.size(); ++index) {
      if (armOf(arms.clauses[index].condition, local.name) != static_cast<std::int64_t>(index)) {
        errors_->fail(arms.clauses[index].line, std::format("arm {} of a choice does not test {} "
                                                            "== {}",
                                                            index, local.name, index));
        return;
      }
      blocks.push_back(&arms.clauses[index].body);
    }
    // Without an else, the values past the last arm run nothing.
    blocks.push_back(arms.hasElse ? &arms.otherwise : &empty);
  } else {
    errors_->fail(arms.line, "a choice is its local and one if chain (or do block) with its arms");
    return;
  }
  auto instruction = choiceInstruction(local, blocks.size(), *errors_);
  if (!instruction) {
    return;
  }
  // The cancel arm of a selection without its end marker starts with the improvement's guard,
  // which is no instruction of the original; a selection without it has its marker (or comes
  // from a module written before the guard, which runs the same).
  LuaBlock cancelArm;
  if (instruction->role == FlowRole::Selection) {
    const LuaBlock& last = *blocks.back();
    instruction->cancelMarker = last.empty() || !isCancelGuard(last.front());
    if (!instruction->cancelMarker) {
      cancelArm.assign(std::next(last.begin()), last.end());
      blocks.back() = &cancelArm;
    }
  }
  ChoiceStatement choice{.instruction = builder_->place(local.line, std::move(*instruction)),
                         .arms = {}};
  for (const LuaBlock* block : blocks) {
    StatementList arm;
    liftBlock(*block, arm);
    choice.arms.push_back(std::move(arm));
  }
  out.push_back({std::move(choice)});
}

// do local stateN = <initial> while true do if stateN == 0 then ... elseif stateN == 1 then ...
// end end [if stateN == nil then <break> end] end, as the emitter writes a state machine.
void StatementLifter::liftMachine(const LuaStatement& statement, StatementList& out) {
  const LuaStatement& local = statement.body[0];
  const LuaStatement& loop = statement.body[1];
  const bool propagates =
      statement.body.size() == 3 && propagatesEnd(statement.body[2], local.name);
  if (valueOf(loop).kind != LuaExpression::Kind::True || loop.body.size() > 1 ||
      (statement.body.size() > 2 && !propagates)) {
    errors_->fail(local.line, "a state machine is its local, one while true do with an if per "
                              "state and the break that leaves it");
    return;
  }
  StateMachineStatement machine{.initial = static_cast<std::size_t>(valueOf(local).number),
                                .states = {}};
  machines_.push_back(local.name);
  if (!loop.body.empty()) {
    liftStates(loop.body.front(), local.name, machine);
  }
  machines_.pop_back();
  out.push_back({std::move(machine)});
}

// The loop's if, with an arm per state: if stateN == 0 then ... elseif stateN == 1 then ... end.
void StatementLifter::liftStates(const LuaStatement& dispatch, const std::string& variable,
                                 StateMachineStatement& machine) {
  if (dispatch.kind != LuaStatement::Kind::If || dispatch.hasElse) {
    errors_->fail(dispatch.line, "the loop of a state machine is one if with an arm per state");
    return;
  }
  for (std::size_t index = 0; index < dispatch.clauses.size() && !errors_->failed(); ++index) {
    if (armOf(dispatch.clauses[index].condition, variable) != static_cast<std::int64_t>(index)) {
      errors_->fail(dispatch.clauses[index].line,
                    std::format("state {} of a state machine does not test {} == {}", index,
                                variable, index));
      return;
    }
    MachineState state{.state = index, .body = {}};
    liftBlock(dispatch.clauses[index].body, state.body);
    machine.states.push_back(std::move(state));
  }
}

} // namespace dwe::formats::script::lua
