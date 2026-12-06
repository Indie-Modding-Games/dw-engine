#include "mechanics/effects/EffectInterpreter.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "mechanics/effects/EffectOp.hpp"
#include "mechanics/effects/EffectOps.hpp"

namespace dwe::game::battle {

namespace {

using assets::EffectComparison;
using assets::EffectInstruction;
using assets::EffectOpcode;
using assets::EffectOperator;
using assets::EffectVariable;
using assets::EffectWidth;

// The original loops until a script stops; a script that never does would hang it. The runner gives
// up after this many instructions in one run.
constexpr std::size_t MaxStepsPerRun = std::size_t{1} << 16U;
constexpr std::int32_t NoAddress = std::numeric_limits<std::int32_t>::min();
constexpr std::uint32_t ShiftMask = 31;
// find_hit_entity only says where the effect is (Drill Spin's rocks end on reaching the target,
// every one of them), so it measures the bodies live too; the hits stay the battle's.
constexpr std::string_view FindHitEntity = "find_hit_entity";

// BTL_EFE_COMPARISONS: the variable, widened with its sign, against the register; the branch is
// taken when the comparison returns 0 (BTL_compareEqual, BTL_compareNotEqual, BTL_compareLess,
// BTL_compareLessOrEqual, BTL_compareGreater, BTL_compareGreaterOrEqual).
bool holds(EffectComparison comparison, std::int32_t variable, std::int32_t value) {
  switch (comparison) {
  case EffectComparison::Equal:
    return variable == value;
  case EffectComparison::NotEqual:
    return variable != value;
  case EffectComparison::Less:
    return variable < value;
  case EffectComparison::LessOrEqual:
    return variable <= value;
  case EffectComparison::Greater:
    return variable > value;
  case EffectComparison::GreaterOrEqual:
    return variable >= value;
  }
  return false;
}

// The processor's divide: by zero it answers -1 for a dividend from 0 up and 1 below it, with the
// dividend as the remainder; the lowest number by -1 stays itself, remainder 0.
std::int32_t quotient(std::int32_t dividend, std::int32_t divisor) {
  if (divisor == 0) {
    return dividend >= 0 ? -1 : 1;
  }
  return static_cast<std::int32_t>(static_cast<std::int64_t>(dividend) / divisor);
}
std::int32_t remainder(std::int32_t dividend, std::int32_t divisor) {
  if (divisor == 0) {
    return dividend;
  }
  return static_cast<std::int32_t>(static_cast<std::int64_t>(dividend) % divisor);
}

// variable <op>= register for one row of BTL_EFE_VARIABLE_OPERATORS (BTL_setInt8Variable,
// BTL_addInt8Variable, BTL_subtractInt8Variable, BTL_multiplyInt8Variable, BTL_divideInt8Variable,
// BTL_moduloInt8Variable, BTL_shiftLeftInt8Variable, BTL_shiftRightInt8Variable; the same eight
// for 16 bits: BTL_setInt16Variable, BTL_addInt16Variable, BTL_subtractInt16Variable,
// BTL_multiplyInt16Variable, BTL_divideInt16Variable, BTL_moduloInt16Variable,
// BTL_shiftLeftInt16Variable, BTL_shiftRightInt16Variable; and for 32: BTL_setInt32Variable,
// BTL_addInt32Variable, BTL_subtractInt32Variable, BTL_multiplyInt32Variable,
// BTL_divideInt32Variable, BTL_moduloInt32Variable, BTL_shiftLeftInt32Variable,
// BTL_shiftRightInt32Variable). The variable comes widened with its sign and the caller keeps its
// low bytes. The 16-bit operators cut the register to 16 bits first, which only a divide or a
// remainder can tell (a register of 0x10000 divides by zero); the 8-bit ones use it whole. A shift
// takes the register's low five bits.
std::int32_t apply(EffectOperator op, EffectWidth width, std::int32_t variable,
                   std::int32_t value) {
  if (width == EffectWidth::Int16) {
    value = static_cast<std::int16_t>(value);
  }
  const auto bits = static_cast<std::uint32_t>(variable);
  const auto other = static_cast<std::uint32_t>(value);
  switch (op) {
  case EffectOperator::Set:
    return value;
  case EffectOperator::Add:
    return static_cast<std::int32_t>(bits + other);
  case EffectOperator::Subtract:
    return static_cast<std::int32_t>(bits - other);
  case EffectOperator::Multiply:
    return static_cast<std::int32_t>(bits * other);
  case EffectOperator::Divide:
    return quotient(variable, value);
  case EffectOperator::Modulo:
    return remainder(variable, value);
  case EffectOperator::ShiftLeft:
    return static_cast<std::int32_t>(bits << (other & ShiftMask));
  case EffectOperator::ShiftRight:
    return variable >> (other & ShiftMask);
  }
  return variable;
}

} // namespace

// battle_effect.c: BTL_runEFEScript.
void EffectInterpreter::run(std::size_t slot, std::uint32_t script) {
  EffectRegisters& regs = engine_.registers;
  regs.slot = slot;
  EffectSlot& target = engine_.slots[slot];
  regs.stack.clear();
  regs.calls.clear();
  regs.aborted = false;
  std::optional<std::size_t> at = target.script.instructionAt(script);
  for (std::size_t steps = 0; at && !regs.aborted && steps < MaxStepsPerRun; ++steps) {
    at = step(target, *at);
  }
  if (regs.subEffect < target.subEffects.size()) {
    EffectSubEffect& subEffect = target.subEffects[regs.subEffect];
    if (subEffect.instance && target.frameOf(subEffect.instance) == FreeFrame) {
      subEffect.tick.reset();
    }
  }
}

// One instruction (battle_effect.c: BTL_dispatchEFEOpcode: the handler of BTL_jtbl_80073604 its
// opcode, the instruction's low byte, names). Returns the next one, or nothing when the script
// stops.
std::optional<std::size_t> EffectInterpreter::step(EffectSlot& slot, std::size_t at) {
  EffectRegisters& regs = engine_.registers;
  const EffectInstruction& in = slot.script.instructions[at];
  const std::size_t next = at + 1;
  const auto jump = [&slot](std::int32_t target) {
    return slot.script.instructionAt(static_cast<std::uint32_t>(target));
  };
  switch (in.opcode) {
  case EffectOpcode::LoadImmediate:
    regs.value = in.value;
    return next;
  case EffectOpcode::LoadVariable:
    regs.value = slot.read(address(in.variable), in.width);
    return next;
  case EffectOpcode::LoadRandom:
    regs.value = static_cast<std::int32_t>(engine_.rolls.draw());
    return next;
  case EffectOpcode::LoadIndexed: {
    const std::int32_t index = slot.read(address(in.variable), in.indexWidth);
    regs.value = slot.read(in.target + (index * static_cast<std::int32_t>(in.width)), in.width);
    return next;
  }
  case EffectOpcode::ApplyOperator: {
    const std::int32_t where = address(in.variable);
    slot.write(where, in.width, apply(in.op, in.width, slot.read(where, in.width), regs.value));
    return next;
  }
  case EffectOpcode::BranchIf:
    if (holds(in.comparison, slot.read(address(in.variable), in.width), regs.value)) {
      return jump(in.target);
    }
    return next;
  case EffectOpcode::Jump:
    return jump(in.target);
  case EffectOpcode::PushImmediate:
    regs.stack.push_back(in.value);
    return next;
  case EffectOpcode::PushVariable:
    regs.stack.push_back(slot.read(address(in.variable), in.width));
    return next;
  case EffectOpcode::PushAddress:
    regs.stack.push_back(address(in.variable));
    return next;
  case EffectOpcode::Call:
    regs.calls.push_back(
        {.returnTo = next, .subEffect = regs.subEffect, .targetCursor = regs.targetCursor});
    return jump(in.target);
  case EffectOpcode::SubOp:
    subOp(slot, in);
    return next;
  case EffectOpcode::Return:
    return returnFrom();
  case EffectOpcode::PopToVariable:
    slot.write(address(in.variable), EffectWidth::Int32, pop());
    return next;
  case EffectOpcode::Spawn:
    return spawn(slot, in, next);
  case EffectOpcode::Stop:
  case EffectOpcode::Stop6:
  case EffectOpcode::Stop8:
    return std::nullopt;
  }
  return std::nullopt;
}

// battle_effect.c: BTL_returnFromEFESubroutine: back to the caller, its sub-effect and its entity
// cursor, or the end of the script when nothing called it.
std::optional<std::size_t> EffectInterpreter::returnFrom() {
  EffectRegisters& regs = engine_.registers;
  if (regs.calls.empty()) {
    return std::nullopt;
  }
  const EffectCallFrame frame = regs.calls.back();
  regs.calls.pop_back();
  regs.subEffect = frame.subEffect;
  regs.targetCursor = frame.targetCursor;
  const EffectSubEffect& subEffect = engine_.slots[regs.slot].subEffects[regs.subEffect];
  regs.current = subEffect.instance;
  regs.previous = subEffect.parent;
  return frame.returnTo;
}

// battle_effect.c: BTL_spawnEFESubEffect: the first free instance of the table and the first idle
// sub-effect from the running one on; the script goes on as that sub-effect. With either missing it
// returns as from a call.
std::optional<std::size_t> EffectInterpreter::spawn(EffectSlot& slot, const EffectInstruction& in,
                                                    std::size_t next) {
  EffectRegisters& regs = engine_.registers;
  std::optional<std::uint32_t> instance;
  std::size_t index = 0;
  for (; std::cmp_less(index, in.count); ++index) {
    const auto at =
        static_cast<std::uint32_t>(in.target + (static_cast<std::int32_t>(index) * in.stride));
    if (slot.frameOf(at) == FreeFrame) {
      instance = at;
      break;
    }
  }
  if (!instance) {
    return returnFrom();
  }
  if (!regs.activeSection) {
    regs.activeSection = index;
  }
  std::size_t free = regs.subEffect;
  while (free < slot.subEffects.size() && slot.subEffects[free].tick) {
    ++free;
  }
  if (free >= slot.subEffects.size()) {
    return returnFrom();
  }
  const std::optional<FighterId> source = slot.subEffects[regs.subEffect].source;
  const std::optional<FighterId> target = slot.subEffects[regs.subEffect].target;
  const std::optional<std::size_t> stopped = slot.started ? slot.started : regs.activeSection;
  const bool fromLine = regs.current.has_value() && regs.subEffect != stopped;
  const std::optional<std::int32_t> detached =
      free == stopped
          ? std::nullopt
          : (fromLine ? slot.subEffects[regs.subEffect].detached : std::optional{slot.tick});
  regs.subEffect = free;
  regs.previous = regs.current;
  regs.current = instance;
  EffectSubEffect& spawned = slot.subEffects[free];
  spawned.instance = regs.current;
  spawned.parent = regs.previous;
  spawned.detached = detached;
  // The first spawn of a start takes the attacker and its target; the others their parent's.
  spawned.source = regs.previous ? source : regs.startSource;
  spawned.target = regs.previous ? target : regs.startTarget;
  regs.targetCursor = 0;
  return next;
}

void EffectInterpreter::subOp(EffectSlot& slot, const EffectInstruction& in) {
  std::vector<std::int32_t> args(in.argCount);
  for (std::size_t k = args.size(); k-- > 0;) {
    args[k] = pop();
  }
  const EffectOp op{.engine = engine_,
                    .slot = slot,
                    .index = static_cast<std::size_t>(&slot - engine_.slots.data())};
  const bool probing = engine_.probe.on;
  if (transformOp(op, in.sub, args) || vectorOp(op, in.sub, args) || drawOp(op, in.sub, args) ||
      screenOp(op, in.sub, args) || lineOp(op, in.sub, args) || quadOp(op, in.sub, args) ||
      fighterOp(op, in.sub, args) ||
      ((probing || in.sub == FindHitEntity) && touchOp(op, in.sub, args)) ||
      (!probing && engine_.fx.add(op, in.sub, args))) {
    return;
  }
  scriptOp(op, in.sub, args);
}

std::int32_t EffectInterpreter::pop() {
  std::vector<std::int32_t>& stack = engine_.registers.stack;
  if (stack.empty()) {
    return 0;
  }
  const std::int32_t value = stack.back();
  stack.pop_back();
  return value;
}

std::int32_t EffectInterpreter::address(const EffectVariable& variable) const {
  if (variable.base) {
    return variable.offset;
  }
  const std::optional<std::uint32_t>& current = engine_.registers.current;
  if (!current) {
    return NoAddress;
  }
  return static_cast<std::int32_t>(*current) + variable.offset;
}

} // namespace dwe::game::battle
