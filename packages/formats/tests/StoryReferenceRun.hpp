#pragma once

// The reference interpreter of story_lua: runs a listing as script_interp.c does (tickScript,
// scriptIfInstruction, scriptInstruction10to27).

#include <ScriptListing.hpp>
#include <ScriptLuaEmitter.hpp>
#include <ScriptStoryApiNames.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "StoryWorld.hpp"

namespace story_lua {

template <typename Value>
bool compareValues(std::int32_t op, Value lhs, Value rhs) {
  switch (op & 7) {
  case 0:
    return lhs == rhs;
  case 1:
    return lhs != rhs;
  case 2:
    return lhs >= rhs;
  case 3:
    return lhs <= rhs;
  case 4:
    return lhs > rhs;
  case 5:
    return lhs < rhs;
  default:
    return false;
  }
}

inline bool compareUnsigned(std::int32_t op, std::uint32_t lhs, std::uint32_t rhs) {
  return compareValues(op, lhs, rhs);
}

inline bool compareSigned(std::int32_t op, std::int32_t lhs, std::int32_t rhs) {
  return compareValues(op, lhs, rhs);
}

inline std::int32_t operand(const dwe::formats::script::Condition& condition,
                            std::string_view name) {
  const auto found =
      std::ranges::find(condition.arguments, name, &dwe::formats::script::Argument::name);
  return found == condition.arguments.end() ? 0 : found->value;
}

inline std::size_t slot(std::int32_t value) {
  return static_cast<std::size_t>(value) % TableSize;
}

// script_interp.c: scriptIfInstruction and script_value.c: scriptCompare*.
inline bool evaluate(const dwe::formats::script::Condition& condition, const World& world) {
  const auto compare = operand(condition, "compare");
  const auto value = operand(condition, "value");
  switch (condition.test) {
  case ConditionTest::Trigger: {
    const bool set = world.triggers.at(static_cast<std::size_t>(operand(condition, "trigger")));
    return (condition.code & 7U) == 0 ? set : !set;
  }
  case ConditionTest::Pstat:
    return compareUnsigned(condition.code, world.vars.at(slot(operand(condition, "pstat"))),
                           static_cast<std::uint32_t>(value));
  case ConditionTest::Stat: {
    const auto stat = operand(condition, "stat");
    if (stat == SignedStat) {
      return compareSigned(compare, world.stats.at(slot(stat)),
                           static_cast<std::int16_t>(static_cast<std::uint16_t>(value)));
    }
    return compareUnsigned(compare, static_cast<std::uint16_t>(world.stats.at(slot(stat))),
                           static_cast<std::uint16_t>(value));
  }
  case ConditionTest::Card:
    return compareUnsigned(compare, world.cards.at(slot(operand(condition, "card"))),
                           static_cast<std::uint16_t>(value));
  case ConditionTest::ItemCount:
    return compareUnsigned(compare, world.items.at(slot(operand(condition, "item"))),
                           static_cast<std::uint16_t>(value));
  case ConditionTest::Money:
    return compareUnsigned(compare, world.money, static_cast<std::uint32_t>(value));
  case ConditionTest::Move:
    return world.moves.at(slot(operand(condition, "move"))) != (operand(condition, "negate") != 0);
  case ConditionTest::Condition:
    return ((world.condition & static_cast<std::uint32_t>(operand(condition, "mask"))) != 0) !=
           (operand(condition, "negate") != 0);
  case ConditionTest::WideRegister:
  case ConditionTest::WideItemCount:
  case ConditionTest::Recruited:
  case ConditionTest::PartnerSpecies:
  case ConditionTest::GotoIfTrue:
  case ConditionTest::GotoIfFalse:
    break;
  }
  return false;
}

// The call the module makes for an instruction: its op and operands, pads and labels left out. A
// species operand is its id when `species` (the ids by disc number) has it, as the lifter writes
// it.
inline std::string callOf(const ListingInstruction& instruction, std::string_view textSource,
                          std::span<const std::string> species = {}) {
  std::string out = std::string{dwe::formats::script::storyFunctionName(instruction.op)} + "(";
  bool first = true;
  const auto add = [&](const std::string& text) {
    out += (first ? "" : ",") + text;
    first = false;
  };
  if (instruction.role == FlowRole::Selection) {
    add(dwe::formats::script::luaTextKey(textSource, instruction.offset));
    add(std::to_string(instruction.targets.size()));
    return out + ")";
  }
  if (instruction.text) {
    add(dwe::formats::script::luaTextKey(textSource, instruction.offset));
    return out + ")";
  }
  for (const auto& argument : instruction.arguments) {
    if (argument.kind == dwe::formats::script::ArgumentKind::Species && argument.value >= 0 &&
        std::cmp_less(argument.value, species.size())) {
      add(species[static_cast<std::size_t>(argument.value)]);
    } else if (argument.kind != dwe::formats::script::ArgumentKind::Pad &&
               argument.kind != dwe::formats::script::ArgumentKind::Label) {
      add(std::to_string(argument.value));
    }
  }
  return out + ")";
}

// One run of a listing from an entry. Each step returns the run's status once it stops.
class ReferenceRun {
public:
  ReferenceRun(const ScriptListing& listing, const World& world, std::string_view textSource)
      : listing_(&listing), world_(&world), textSource_(textSource) {}

  Outcome run(std::size_t entry, const RunLimits& limits) {
    pc_ = entry;
    for (std::size_t taken = 0; taken < limits.referenceSteps; ++taken) {
      if (pc_ >= listing_->instructions.size()) {
        return finish("error");
      }
      if (const auto status = step(listing_->instructions[pc_])) {
        return finish(*status);
      }
    }
    return finish("cut");
  }

private:
  using Status = std::optional<std::string_view>;

  Outcome finish(std::string_view status) {
    outcome_.status = status;
    return std::move(outcome_);
  }

  std::size_t at(std::uint32_t offset) const {
    return listing_->indexAt(offset).value_or(listing_->instructions.size());
  }

  bool record(const ListingInstruction& instruction) {
    if (outcome_.events.size() >= EventLimit) {
      return false;
    }
    outcome_.events.push_back(callOf(instruction, textSource_));
    return true;
  }

  Status step(const ListingInstruction& instruction) {
    switch (instruction.role) {
    case FlowRole::Plain:
    case FlowRole::LoadScript:
    case FlowRole::FileCall:
      return recordAndGoOn(instruction);
    case FlowRole::FileJump:
    case FlowRole::MapChange:
      return record(instruction) ? "ended" : "cut";
    case FlowRole::Call:
      stack_.push_back(pc_ + 1);
      pc_ = at(instruction.targets.front());
      return std::nullopt;
    case FlowRole::Return:
      return goBack();
    case FlowRole::Jump:
      pc_ = at(instruction.targets.front());
      return std::nullopt;
    case FlowRole::If:
      pc_ = afterIf(instruction).value_or(pc_ + 1);
      return std::nullopt;
    case FlowRole::Switch:
      return switchOn(instruction);
    case FlowRole::Selection:
      return select(instruction);
    case FlowRole::EndSection:
    case FlowRole::EndScript:
      return "ended";
    case FlowRole::Data:
      return "error";
    }
    return std::nullopt;
  }

  Status recordAndGoOn(const ListingInstruction& instruction) {
    if (!record(instruction)) {
      return "cut";
    }
    ++pc_;
    return std::nullopt;
  }

  Status goBack() {
    if (stack_.empty()) {
      return "returned";
    }
    pc_ = stack_.back();
    stack_.pop_back();
    return std::nullopt;
  }

  // Where an IF jumps: the target of the first goto entry its result so far takes, if any.
  std::optional<std::size_t> afterIf(const ListingInstruction& instruction) const {
    bool result = false;
    for (std::size_t index = 0; index < instruction.conditions.size(); ++index) {
      const auto& condition = instruction.conditions[index];
      if (condition.test != ConditionTest::GotoIfTrue &&
          condition.test != ConditionTest::GotoIfFalse) {
        result = combined(result, condition.combine, evaluate(condition, *world_));
        continue;
      }
      if (result == (condition.test == ConditionTest::GotoIfTrue)) {
        const auto jump = std::ranges::find(instruction.conditionalJumps, index,
                                            &dwe::formats::script::ConditionalJump::entry);
        return at(jump->target);
      }
    }
    return std::nullopt;
  }

  static bool combined(bool result, dwe::formats::script::Combine combine, bool holds) {
    switch (combine) {
    case dwe::formats::script::Combine::And:
      return result && holds;
    case dwe::formats::script::Combine::Or:
      return result || holds;
    case dwe::formats::script::Combine::Replace:
      return holds;
    }
    return result;
  }

  Status switchOn(const ListingInstruction& instruction) {
    if (instruction.targets.empty()) {
      return "error";
    }
    const std::size_t value = world_->vars.at(slot(instruction.argument("pstat").value_or(0)));
    pc_ = at(instruction.targets[std::min(value, instruction.targets.size() - 1)]);
    return std::nullopt;
  }

  Status select(const ListingInstruction& instruction) {
    if (!record(instruction)) {
      return "cut";
    }
    const std::size_t pick = world_->picks.at(picked_++) % (instruction.targets.size() + 1);
    pc_ = pick < instruction.targets.size() ? at(instruction.targets[pick]) : pc_ + 1;
    return std::nullopt;
  }

  const ScriptListing* listing_;
  const World* world_;
  std::string_view textSource_;
  Outcome outcome_;
  std::vector<std::size_t> stack_;
  std::size_t picked_ = 0;
  std::size_t pc_ = 0;
};

inline Outcome runReference(const ScriptListing& listing, std::size_t entry, const World& world,
                            std::string_view textSource, const RunLimits& limits) {
  return ReferenceRun{listing, world, textSource}.run(entry, limits);
}

} // namespace story_lua
