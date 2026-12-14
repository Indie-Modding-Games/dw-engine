#include "script/LuaEmitConditions.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "listing_vocabulary.hpp"

namespace dwe::formats::script::lua_emit {

namespace {

// The stat that script_value.c: scriptCompareStat compares as a signed 16-bit value
// (SCRIPT_STAT_HAPPINESS).
constexpr std::int32_t SignedStat = 9;
constexpr std::int64_t Unsigned16 = 0x10000;
constexpr std::int64_t Signed16Limit = 0x8000;
constexpr std::int64_t Unsigned32 = 0x100000000;

constexpr std::array<std::string_view, 6> CompareOperators = {"==", "~=", ">=", "<=", ">", "<"};

std::optional<std::int32_t> conditionArgument(const Condition& condition, std::string_view name) {
  return argumentNamed(condition.arguments, name);
}

std::int32_t argumentOr0(const Condition& condition, std::string_view name) {
  return conditionArgument(condition, name).value_or(0);
}

// The Lua operator of a comparison; an error for one the interpreter does not have.
std::string_view compareOperator(std::int32_t compare, std::uint32_t at, LuaEmitText& out) {
  if (compare < 0 || std::cmp_greater_equal(compare, CompareOperators.size())) {
    out.setError(
        std::format("the IF at {:#06x} has a comparison the interpreter does not have", at));
    return {};
  }
  return CompareOperators[static_cast<std::size_t>(compare)];
}

std::string compared(const Condition& condition, const std::string& read, std::int64_t constant,
                     std::uint32_t at, LuaEmitText& out) {
  const std::string_view op =
      compareOperator(conditionArgument(condition, "compare").value_or(-1), at, out);
  return std::format("{} {} {}", read, op, constant);
}

std::string negated(const Condition& condition, const std::string& read) {
  return argumentOr0(condition, "negate") != 0 ? "not " + read : read;
}

std::string triggerTest(const Condition& condition) {
  const std::string read = std::format("story.trigger({})", argumentOr0(condition, "trigger"));
  return (condition.code & vocabulary::LowBits) != 0 ? "not " + read : read;
}

std::string pstatTest(const Condition& condition, std::uint32_t at, LuaEmitText& out) {
  const std::string_view op = compareOperator(condition.code & vocabulary::LowBits, at, out);
  return std::format("story.var({}) {} {}", argumentOr0(condition, "pstat"), op,
                     argumentOr0(condition, "value"));
}

std::string statTest(const Condition& condition, std::uint32_t at, LuaEmitText& out) {
  const std::int32_t stat = argumentOr0(condition, "stat");
  std::int64_t constant = argumentOr0(condition, "value") & (Unsigned16 - 1);
  if (stat == SignedStat && constant >= Signed16Limit) {
    constant -= Unsigned16;
  }
  return compared(condition, std::format("story.stat({})", stat), constant, at, out);
}

// A count the game compares as an unsigned 16-bit value: cards, items or a wide register.
std::string countTest(const Condition& condition, std::string_view read, std::string_view operand,
                      std::uint32_t at, LuaEmitText& out) {
  return compared(condition, std::format("story.{}({})", read, argumentOr0(condition, operand)),
                  argumentOr0(condition, "value") & (Unsigned16 - 1), at, out);
}

// An item count: the item by its id when `items` names it.
std::string itemTest(const Condition& condition, std::string_view read,
                     std::span<const std::string> items, std::uint32_t at, LuaEmitText& out) {
  const std::string item = idOrNumber(items, argumentOr0(condition, vocabulary::ItemOperand));
  return compared(condition, std::format("story.{}({})", read, item),
                  argumentOr0(condition, "value") & (Unsigned16 - 1), at, out);
}

std::string moneyTest(const Condition& condition, std::uint32_t at, LuaEmitText& out) {
  std::int64_t constant = argumentOr0(condition, "value");
  if (constant < 0) {
    constant += Unsigned32;
  }
  return compared(condition, "story.money()", constant, at, out);
}

std::string wrap(const Expression& expression) {
  return expression.combined ? "(" + expression.text + ")" : expression.text;
}

// The expression after one more entry of the IF.
void combine(Expression& result, Combine combine, const std::string& next) {
  switch (combine) {
  case Combine::Replace:
    if (!result.alwaysFalse) {
      result.replaced.push_back(result.text);
    }
    result.text = next;
    result.combined = false;
    result.alwaysFalse = false;
    break;
  case Combine::And:
    if (!result.alwaysFalse) {
      result.text = std::format("{} and {}", wrap(result), next);
      result.combined = true;
    }
    break;
  case Combine::Or:
    result.text = result.alwaysFalse ? next : std::format("{} or {}", wrap(result), next);
    result.combined = !result.alwaysFalse;
    result.alwaysFalse = false;
    break;
  }
}

} // namespace

std::string testText(const Condition& condition, std::span<const std::string> items,
                     std::uint32_t at, LuaEmitText& out) {
  switch (condition.test) {
  case ConditionTest::Trigger:
    return triggerTest(condition);
  case ConditionTest::Pstat:
    return pstatTest(condition, at, out);
  case ConditionTest::Stat:
    return statTest(condition, at, out);
  case ConditionTest::Card:
    return countTest(condition, "cards", "card", at, out);
  case ConditionTest::ItemCount:
    return itemTest(condition, "items", items, at, out);
  case ConditionTest::Money:
    return moneyTest(condition, at, out);
  case ConditionTest::WideRegister:
    return countTest(condition, "wreg", "register", at, out);
  case ConditionTest::WideItemCount:
    return itemTest(condition,
                    (argumentOr0(condition, "flags") & 1) != 0 ? "items_with_keeper" : "items",
                    items, at, out);
  case ConditionTest::Move:
    return negated(condition, std::format("story.knows_move({})", argumentOr0(condition, "move")));
  case ConditionTest::Condition:
    return negated(condition,
                   std::format("story.has_condition({})", argumentOr0(condition, "mask")));
  case ConditionTest::Recruited:
    return negated(condition, std::format("story.recruited(\"{}\")", condition.species));
  case ConditionTest::PartnerSpecies:
    return std::format("story.partner_species() {} \"{}\"",
                       argumentOr0(condition, "negate") != 0 ? "~=" : "==", condition.species);
  case ConditionTest::GotoIfTrue:
  case ConditionTest::GotoIfFalse:
    break;
  }
  return "false";
}

Expression foldCondition(const ScriptListing& listing, const BranchCondition& condition,
                         std::span<const std::string> items, LuaEmitText& out) {
  if (condition.instruction >= listing.instructions.size()) {
    out.setError(
        std::format("a branch names instruction {}, past the listing", condition.instruction));
    return {.text = "false", .alwaysFalse = true, .replaced = {}};
  }
  const ListingInstruction& instruction = listing.instructions[condition.instruction];
  Expression result{.text = "false", .combined = false, .alwaysFalse = true, .replaced = {}};
  const std::size_t end = std::min(condition.entry, instruction.conditions.size());
  for (std::size_t index = 0; index < end; ++index) {
    const Condition& entry = instruction.conditions[index];
    if (entry.test == ConditionTest::GotoIfTrue || entry.test == ConditionTest::GotoIfFalse) {
      continue;
    }
    combine(result, entry.combine, testText(entry, items, instruction.offset, out));
  }
  return result;
}

std::string replacedNote(const Expression& condition) {
  if (condition.replaced.empty()) {
    return {};
  }
  std::string terms;
  for (const std::string& term : condition.replaced) {
    terms += (terms.empty() ? "" : ", ") + term;
  }
  return std::format(" -- the original drops {}: a test with no and/or replaces the result", terms);
}

} // namespace dwe::formats::script::lua_emit
