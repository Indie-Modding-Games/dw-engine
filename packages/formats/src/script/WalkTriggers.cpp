#include "script/WalkTriggers.hpp"

#include <algorithm>
#include <utility>

#include "listing_vocabulary.hpp"
#include "script/RoutineWrites.hpp"

namespace dwe::formats::script::guarded_walk {

namespace {

// The instructions besides set_trigger and unset_trigger that run game code which sets or clears
// triggers: the routines of the game (routine_writes.hpp), give_item, whose result is in trigger 0
// (script_interp.c: scriptInstruction28to3F), and compare_date, whose result is in its trigger
// (script_value.c: scriptCompareDate).
constexpr std::string_view RoutineOperand = "routine";
// The highest routine number the game's call_routine and call_digimon_routine encode (one byte).
constexpr std::int32_t LastRoutineByte = 0xFF;
constexpr std::string_view GiveItemOp = "give_item";
constexpr std::uint16_t GiveItemResultTrigger = 0; // clear when the item was given
constexpr std::string_view CompareDateOp = "compare_date";

// The triggers an instruction may write, the triggers of the frame among them, or any trigger.
struct Writes {
  bool any = false;
  std::vector<std::uint16_t> triggers;
};

std::optional<Writes> routineWritten(const ListingInstruction& instruction) {
  const auto routine = instruction.argument(RoutineOperand);
  // A number past a byte is no routine of the game but an engine's own (a story patch's, as the
  // shop job's 256 and on), which writes no trigger.
  const bool gameRoutine = routine && *routine >= 0 && *routine <= LastRoutineByte;
  const RoutineWrites* writes =
      gameRoutine ? routineWrites(instruction.op, static_cast<std::uint8_t>(*routine)) : nullptr;
  if (writes == nullptr) {
    return std::nullopt;
  }
  return Writes{.any = writes->set == WriteSet::Any, .triggers = writes->triggers};
}

std::optional<Writes> writesOf(const ListingInstruction& instruction) {
  if (instruction.op == CallRoutineOp || instruction.op == CallDigimonRoutineOp) {
    return routineWritten(instruction);
  }
  if (instruction.op == GiveItemOp) {
    return Writes{.any = false, .triggers = {GiveItemResultTrigger}};
  }
  if (instruction.op == CompareDateOp) {
    const auto number = instruction.argument(TriggerOperand);
    return number ? Writes{.any = false, .triggers = {static_cast<std::uint16_t>(*number)}}
                  : Writes{.any = true, .triggers = {}};
  }
  return std::nullopt;
}

std::optional<bool> combined(std::optional<bool> result, Combine combine, bool value) {
  switch (combine) {
  case Combine::Replace:
    return value;
  case Combine::And:
    return result.value_or(false) && value;
  case Combine::Or:
    return result.value_or(false) || value;
  }
  return result;
}

} // namespace

std::optional<std::vector<std::uint16_t>> triggersWrittenBy(const ListingInstruction& instruction) {
  auto writes = writesOf(instruction);
  if (!writes) {
    return std::nullopt;
  }
  if (writes->any) {
    return std::vector<std::uint16_t>{};
  }
  std::erase_if(writes->triggers, [](std::uint16_t trigger) {
    return std::ranges::contains(TriggersOfTheFrame, trigger);
  });
  if (writes->triggers.empty()) {
    return std::nullopt;
  }
  return std::move(writes->triggers);
}

std::vector<Condition> testsBefore(const ListingInstruction& instruction, std::size_t entry) {
  std::vector<Condition> tests;
  for (std::size_t index = 0; index < entry && index < instruction.conditions.size(); ++index) {
    const Condition& condition = instruction.conditions[index];
    if (condition.test != ConditionTest::GotoIfTrue &&
        condition.test != ConditionTest::GotoIfFalse) {
      tests.push_back(condition);
    }
  }
  return tests;
}

std::optional<bool> knownResult(const std::vector<Condition>& tests, const PathState& state) {
  std::optional<bool> result;
  for (const Condition& test : tests) {
    const auto number = argumentNamed(test.arguments, TriggerOperand);
    if (test.test != ConditionTest::Trigger || !number) {
      return std::nullopt;
    }
    const auto set = state.trigger(static_cast<std::uint16_t>(*number));
    if (!set) {
      return std::nullopt;
    }
    const bool testsClear = (test.code & vocabulary::LowBits) != 0;
    result = combined(result, test.combine, *set != testsClear);
  }
  return result;
}

} // namespace dwe::formats::script::guarded_walk
