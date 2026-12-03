#include <algorithm>
#include <array>
#include <format>
#include <utility>

#include "LuaStoryCalls.hpp"
#include "listing_vocabulary.hpp"

namespace dwe::formats::script::lua {

namespace {

constexpr std::int64_t Unsigned16Mask = 0xFFFF;
constexpr std::int64_t Signed32Limit = 0x80000000;
constexpr std::int64_t Unsigned32 = 0x100000000;

// The comparisons of the story reads, in the order of the listing's compare codes
// (vocabulary::CompareNames: eq, ne, ge, le, gt, lt).
constexpr std::array<std::string_view, 6> CompareOperators = {"==", "~=", ">=", "<=", ">", "<"};
// The comparison that holds when one does not: eq/ne, ge/lt, le/gt.
constexpr std::array<std::size_t, 6> NegatedCompare = {1, 0, 5, 4, 3, 2};

bool isTest(const LuaExpression& expression) {
  const LuaExpression& inner = unwrap(expression);
  return inner.kind != LuaExpression::Kind::And && inner.kind != LuaExpression::Kind::Or;
}

} // namespace

std::int32_t StoryCalls::onlyNumber(const LuaExpression& call) {
  if (call.operands.size() != 1 || call.operands[0].kind != LuaExpression::Kind::Number) {
    errors_->fail(call.line, std::format("story.{} takes one number", call.text));
    return 0;
  }
  return static_cast<std::int32_t>(call.operands[0].number);
}

std::optional<Condition> StoryCalls::test(const LuaExpression& expression, Combine combine) {
  bool negated = false;
  const LuaExpression* read = &unwrap(expression);
  while (read->kind == LuaExpression::Kind::Not) {
    negated = !negated;
    read = &unwrap(read->operands.front());
  }
  std::optional<TestRead> found;
  if (isCallOf(*read, StoryTable)) {
    found = storyTest(*read, negated);
  } else if (read->kind == LuaExpression::Kind::Compare &&
             isCallOf(read->operands[0], StoryTable) &&
             read->operands[1].kind == LuaExpression::Kind::Number) {
    found = comparedRead(*read, negated);
  } else {
    errors_->fail(read->line, "an if tests something else than story.trigger, story.knows_move, "
                              "story.has_condition or a story read compared with a number");
    return std::nullopt;
  }
  if (!found) {
    return std::nullopt;
  }
  return Condition{.code = vocabulary::entryCode(found->kind, found->variant, combine),
                   .test = found->kind,
                   .combine = combine,
                   .arguments = argumentsOf(conditionOperands(found->kind), found->values)};
}

// story.trigger(n), story.knows_move(n) or story.has_condition(mask).
std::optional<StoryCalls::TestRead> StoryCalls::storyTest(const LuaExpression& read, bool negated) {
  TestRead result;
  if (read.text == "trigger") {
    result.values["trigger"] = onlyNumber(read);
    result.variant = negated ? vocabulary::ClearBit : 0;
  } else if (read.text == "knows_move") {
    result.kind = ConditionTest::Move;
    result.values["move"] = onlyNumber(read);
    result.values["negate"] = negated ? 1 : 0;
  } else if (read.text == "has_condition") {
    result.kind = ConditionTest::Condition;
    result.values["mask"] = onlyNumber(read);
    result.values["negate"] = negated ? 1 : 0;
  } else {
    errors_->fail(read.line, std::format("story.{} is no test of an if", read.text));
    return std::nullopt;
  }
  return result;
}

// A story read compared with a number: story.var, stat, cards, items or money.
std::optional<StoryCalls::TestRead> StoryCalls::comparedRead(const LuaExpression& read,
                                                             bool negated) {
  const LuaExpression& reading = read.operands[0];
  const auto found = std::ranges::find(CompareOperators, read.text);
  auto compare = static_cast<std::size_t>(found - CompareOperators.begin());
  if (negated) {
    compare = NegatedCompare.at(compare);
  }
  const std::int64_t constant = read.operands[1].number;
  TestRead result;
  result.values["compare"] = static_cast<std::int32_t>(compare);
  result.values["value"] = static_cast<std::int32_t>(constant & Unsigned16Mask);
  if (reading.text == "var") {
    result.kind = ConditionTest::Pstat;
    result.values["pstat"] = onlyNumber(reading);
    result.values["value"] = static_cast<std::int32_t>(constant);
    result.variant = static_cast<std::uint8_t>(compare);
  } else if (reading.text == "stat") {
    result.kind = ConditionTest::Stat;
    result.values["stat"] = onlyNumber(reading);
  } else if (reading.text == "cards") {
    result.kind = ConditionTest::Card;
    result.values["card"] = onlyNumber(reading);
  } else if (reading.text == "items") {
    result.kind = ConditionTest::ItemCount;
    result.values["item"] = onlyNumber(reading);
  } else if (reading.text == "money") {
    result.kind = ConditionTest::Money;
    if (!reading.operands.empty()) {
      errors_->fail(reading.line, "story.money takes no operands");
    }
    // The emitter writes a negative amount as its unsigned 32-bit value.
    result.values["value"] =
        static_cast<std::int32_t>(constant >= Signed32Limit ? constant - Unsigned32 : constant);
  } else {
    errors_->fail(reading.line, std::format("story.{} is no read an if compares", reading.text));
    return std::nullopt;
  }
  return result;
}

void StoryCalls::flatten(const LuaExpression& expression, Combine combine,
                         std::vector<Condition>& entries) {
  const LuaExpression& inner = unwrap(expression);
  if (inner.kind == LuaExpression::Kind::False && entries.empty() && combine == Combine::Replace) {
    return; // the emitter's `if false then`: no entry
  }
  if (inner.kind != LuaExpression::Kind::And && inner.kind != LuaExpression::Kind::Or) {
    if (auto entry = test(inner, combine)) {
      entries.push_back(std::move(*entry));
    }
    return;
  }
  const Combine joined = inner.kind == LuaExpression::Kind::And ? Combine::And : Combine::Or;
  const LuaExpression& lhs = inner.operands[0];
  const LuaExpression& rhs = inner.operands[1];
  if (isTest(rhs)) {
    flatten(lhs, combine, entries);
    flatten(rhs, joined, entries);
  } else if (isTest(lhs)) {
    flatten(rhs, combine, entries);
    flatten(lhs, joined, entries);
  } else {
    errors_->fail(inner.line, "a condition that is not one chain of tests read left to right, "
                              "such as (a and b) or (c and d): split it into nested ifs");
  }
}

} // namespace dwe::formats::script::lua
