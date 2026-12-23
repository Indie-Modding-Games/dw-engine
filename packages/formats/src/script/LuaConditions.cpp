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
// The highest item the 8-bit item count test holds; past it only the wide test does.
constexpr std::int32_t NarrowItemLimit = 0xFF;

// The comparisons of the story reads, in the order of the listing's compare codes
// (vocabulary::CompareNames: eq, ne, ge, le, gt, lt).
constexpr std::array<std::string_view, 6> CompareOperators = {"==", "~=", ">=", "<=", ">", "<"};
// The comparison that holds when one does not: eq/ne, ge/lt, le/gt.
constexpr std::array<std::size_t, 6> NegatedCompare = {1, 0, 5, 4, 3, 2};

bool isSingle(const LuaExpression& expression) {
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

std::int32_t StoryCalls::itemOf(const LuaExpression& call) {
  if (call.operands.size() == 1 && call.operands[0].kind == LuaExpression::Kind::String) {
    return static_cast<std::int32_t>(itemNumber(call.operands[0].text));
  }
  return onlyNumber(call);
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
  } else if (read->kind == LuaExpression::Kind::Compare &&
             isCallOf(read->operands[0], StoryTable) &&
             read->operands[1].kind == LuaExpression::Kind::String) {
    found = comparedSpecies(*read, negated);
  } else {
    errors_->fail(read->line, "an if tests something else than story.trigger, story.knows_move, "
                              "story.has_condition, story.recruited, a story read compared with a "
                              "number or story.partner_species() compared with an id");
    return std::nullopt;
  }
  if (!found) {
    return std::nullopt;
  }
  return Condition{.code = vocabulary::entryCode(found->kind, found->variant, combine),
                   .test = found->kind,
                   .combine = combine,
                   .arguments = argumentsOf(conditionOperands(found->kind), found->values),
                   .species = std::move(found->species)};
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
  } else if (read.text == "recruited") {
    if (read.operands.size() != 1 || read.operands[0].kind != LuaExpression::Kind::String) {
      errors_->fail(read.line, "story.recruited takes one species id");
      return std::nullopt;
    }
    result.kind = ConditionTest::Recruited;
    result.species = read.operands[0].text;
    result.values["negate"] = negated ? 1 : 0;
  } else {
    errors_->fail(read.line, std::format("story.{} is no test of an if", read.text));
    return std::nullopt;
  }
  return result;
}

// A story read compared with a number: story.var, stat, cards, items, items_with_keeper, wreg or
// money.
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
  } else if (reading.text == "items" || reading.text == "items_with_keeper") {
    const std::int32_t item = itemOf(reading);
    const bool withKeeper = reading.text == "items_with_keeper";
    result.kind = withKeeper || item > NarrowItemLimit ? ConditionTest::WideItemCount
                                                       : ConditionTest::ItemCount;
    result.values[vocabulary::ItemOperand] = item;
    result.values["flags"] = withKeeper ? 1 : 0;
  } else if (reading.text == "wreg") {
    result.kind = ConditionTest::WideRegister;
    result.values["register"] = onlyNumber(reading);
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

// story.partner_species() == or ~= a species id.
std::optional<StoryCalls::TestRead> StoryCalls::comparedSpecies(const LuaExpression& read,
                                                                bool negated) {
  const LuaExpression& reading = read.operands[0];
  if (reading.text != "partner_species" || !reading.operands.empty() ||
      (read.text != "==" && read.text != "~=")) {
    errors_->fail(read.line, "only story.partner_species() is compared with an id, with == or ~=");
    return std::nullopt;
  }
  TestRead result;
  result.kind = ConditionTest::PartnerSpecies;
  result.species = read.operands[1].text;
  result.values["negate"] = (read.text == "~=") != negated ? 1 : 0;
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
  if (isSingle(rhs)) {
    flatten(lhs, combine, entries);
    flatten(rhs, joined, entries);
  } else if (isSingle(lhs)) {
    flatten(rhs, combine, entries);
    flatten(lhs, joined, entries);
  } else {
    errors_->fail(inner.line, "a condition that is not one chain of tests read left to right, "
                              "such as (a and b) or (c and d): split it into nested ifs");
  }
}

} // namespace dwe::formats::script::lua
