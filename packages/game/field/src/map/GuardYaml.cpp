#include "GuardYaml.hpp"

#include <CoreYaml.hpp>
#include <FieldScriptWarps.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace dwe::game::field {

namespace {

using assets::YamlReader;
using core::YamlNode;
using GuardTerm = std::variant<GuardBranch, GuardChoice, GuardRecursion, GuardForget>;

constexpr std::array<std::string_view, 6> ComparisonNames = {"eq", "ne", "ge", "le", "gt", "lt"};

// "script 206, offset 0x069e", from a term's script and offset.
std::string siteOf(YamlReader& reader, const YamlNode& node) {
  std::string site =
      std::format("script {}", reader.integer<std::int32_t>(reader.field(node, "script")));
  if (const auto offset = reader.optionalInteger<std::int32_t>(node, "offset")) {
    site += std::format(", offset 0x{:04x}", *offset);
  }
  return site;
}

Comparison readComparison(YamlReader& reader, const YamlNode& node) {
  const std::string name = reader.text(reader.field(node, "compare"));
  const auto named = std::ranges::find(ComparisonNames, name);
  if (named == ComparisonNames.end()) {
    reader.fail(reader.field(node, "compare"), "compare is eq, ne, ge, le, gt or lt");
    return Comparison::Equal;
  }
  return static_cast<Comparison>(named - ComparisonNames.begin());
}

// The operands of a test the field reads; the keys of any other test are not read.
void readOperands(YamlReader& reader, const YamlNode& node, GuardTest& test) {
  if (test.test == TriggerTestName && reader.expectKeys(node, "a trigger test", {"test", "trigger"},
                                                        {"clear", "combine", "code"})) {
    test.trigger = reader.integer<std::int32_t>(reader.field(node, "trigger"));
    if (const YamlNode* clear = node.find("clear"); clear != nullptr) {
      test.clear = reader.boolean(*clear);
    }
  } else if (test.test == ItemCountTestName &&
             reader.expectKeys(node, "an item count test", {"test", "item", "compare", "value"},
                               {"combine", "code"})) {
    test.operand = reader.integer<std::int32_t>(reader.field(node, "item"));
    test.compare = readComparison(reader, node);
    test.value = reader.integer<std::int64_t>(reader.field(node, "value"));
  } else if (test.test == MoneyTestName &&
             reader.expectKeys(node, "a money test", {"test", "compare", "value"},
                               {"combine", "code"})) {
    test.compare = readComparison(reader, node);
    test.value = reader.integer<std::int64_t>(reader.field(node, "value"));
  } else if (test.test == StatTestName &&
             reader.expectKeys(node, "a stat test", {"test", "stat", "compare", "value"},
                               {"combine", "code"})) {
    test.operand = reader.integer<std::int32_t>(reader.field(node, "stat"));
    test.compare = readComparison(reader, node);
    test.value = reader.integer<std::int64_t>(reader.field(node, "value"));
  } else if (test.test == VariableTestName &&
             reader.expectKeys(node, "a variable test", {"test", "pstat", "compare", "value"},
                               {"combine", "code"})) {
    test.operand = reader.integer<std::int32_t>(reader.field(node, "pstat"));
    test.compare = readComparison(reader, node);
    test.value = reader.integer<std::int64_t>(reader.field(node, "value"));
  } else if (test.test == ConditionTestName &&
             reader.expectKeys(node, "a condition test", {"test", "mask", "negate"},
                               {"combine", "code"})) {
    test.operand = reader.integer<std::int32_t>(reader.field(node, "mask"));
    test.negate = reader.integer<std::int32_t>(reader.field(node, "negate")) != 0;
  }
}

GuardTest readTest(YamlReader& reader, const YamlNode& node) {
  GuardTest test{.test = reader.text(reader.field(node, "test")),
                 .combine = TestCombine::Replace,
                 .trigger = 0,
                 .clear = false,
                 .operand = 0,
                 .compare = Comparison::Equal,
                 .value = 0,
                 .negate = false};
  if (const YamlNode* combine = node.isMapping() ? node.find("combine") : nullptr;
      combine != nullptr) {
    const std::string word = reader.text(*combine);
    if (word == "and") {
      test.combine = TestCombine::And;
    } else if (word == "or") {
      test.combine = TestCombine::Or;
    } else {
      reader.fail(*combine, "combine is and or or");
    }
  }
  readOperands(reader, node, test);
  return test;
}

std::optional<GuardTerm> readRecursion(YamlReader& reader, const YamlNode& term,
                                       const YamlNode& recursion) {
  if (!reader.expectKeys(term, "a recursion term", {"recursion"}) ||
      !reader.expectKeys(recursion, "a recursion", {"script"}, {"offset"})) {
    return std::nullopt;
  }
  return GuardRecursion{.site = siteOf(reader, recursion)};
}

std::optional<GuardTerm> readForget(YamlReader& reader, const YamlNode& term,
                                    const YamlNode& forget) {
  if (!reader.expectKeys(term, "a forget term", {"forget"}) ||
      !reader.expectKeys(forget, "a forget", {"script"}, {"offset", "triggers"})) {
    return std::nullopt;
  }
  GuardForget written{.site = siteOf(reader, forget), .triggers = {}};
  if (const YamlNode* triggers = forget.find("triggers"); triggers != nullptr) {
    for (const YamlNode& trigger : reader.sequence(*triggers, "triggers")) {
      written.triggers.push_back(reader.integer<std::int32_t>(trigger));
    }
  }
  return written;
}

std::optional<GuardTerm> readBranch(YamlReader& reader, const YamlNode& term) {
  if (!reader.expectKeys(term, "an IF term", {"if", "holds"})) {
    return std::nullopt;
  }
  GuardBranch branch{.tests = {}, .holds = reader.boolean(reader.field(term, "holds"))};
  for (const YamlNode& test : reader.sequence(reader.field(term, "if"), "if")) {
    branch.tests.push_back(readTest(reader, test));
  }
  return branch;
}

std::optional<GuardTerm> readChoice(YamlReader& reader, const YamlNode& term) {
  const bool selection = term.find("selection") != nullptr;
  if (!reader.expectKeys(term, "a choice term", {selection ? "selection" : "switch"})) {
    return std::nullopt;
  }
  return GuardChoice{
      .arm = reader.integer<std::int32_t>(reader.field(term, selection ? "selection" : "switch")),
      .selection = selection};
}

// One term; nothing when it is not written as the guard's terms are, which ends the guard.
std::optional<GuardTerm> readTerm(YamlReader& reader, const YamlNode& term) {
  if (!term.isMapping()) {
    reader.fail(term, "a term is a mapping");
    return std::nullopt;
  }
  if (const YamlNode* recursion = term.find("recursion"); recursion != nullptr) {
    return readRecursion(reader, term, *recursion);
  }
  if (const YamlNode* forget = term.find("forget"); forget != nullptr) {
    return readForget(reader, term, *forget);
  }
  if (term.find("if") != nullptr) {
    return readBranch(reader, term);
  }
  return readChoice(reader, term);
}

} // namespace

WarpGuard readGuard(YamlReader& reader, const YamlNode* node) {
  WarpGuard guard;
  if (node == nullptr || !reader.expectKeys(*node, "a guard", {"terms"}, {"unstructured"})) {
    return guard;
  }
  if (const YamlNode* unstructured = node->find("unstructured"); unstructured != nullptr) {
    guard.unstructured = reader.boolean(*unstructured);
  }
  for (const YamlNode& term : reader.sequence(reader.field(*node, "terms"), "terms")) {
    auto read = readTerm(reader, term);
    if (!read) {
      break;
    }
    guard.terms.push_back(std::move(*read));
  }
  return guard;
}

} // namespace dwe::game::field
