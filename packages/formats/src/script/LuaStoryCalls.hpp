#pragma once

#include <ScriptDisassembly.hpp>
#include <ScriptListing.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "LuaAst.hpp"
#include "LuaValues.hpp"

namespace dwe::formats::script::lua {

// The numbers of what a module names by id: species, maps and items, ids by number.
struct ModuleNumbers {
  std::span<const std::string> species;
  std::span<const std::string> maps;
  std::span<const std::string> items;
};

// The calls of the story API in a module: the op a call statement runs and the IF entries of an
// if's condition.
class StoryCalls {
public:
  StoryCalls(LiftErrors& errors, ModuleNumbers numbers) : errors_(&errors), numbers_(numbers) {}

  // The instruction of a call of the story API.
  std::optional<ListingInstruction> instruction(const LuaExpression& call);
  // Whether the call is story.set_recruited(id[, joined]): a pack's state that no walk reads, so it
  // runs nothing. A call without its species id is an error.
  bool isRecruitMark(const LuaExpression& call);
  // The entries of a condition read left to right, as scriptIfInstruction folds them: `(a or b)
  // and c` is a, or b, and c. An and or an or whose right side is a combination is read with its
  // sides swapped (they are pure reads), so `a and (b or c)` is b, or c, and a.
  void flatten(const LuaExpression& expression, Combine combine, std::vector<Condition>& entries);

private:
  // What one test of an if reads: its kind, variant and operand values by name.
  struct TestRead {
    ConditionTest kind = ConditionTest::Trigger;
    std::uint8_t variant = 0;
    std::map<std::string_view, std::int32_t> values;
    std::string species;
  };

  std::optional<std::int64_t> operandValue(const LuaExpression& call, std::size_t index,
                                           const OperandField& field);
  [[nodiscard]] std::int64_t speciesNumber(std::string_view id) const;
  [[nodiscard]] std::int64_t itemNumber(std::string_view id) const;
  // The item a count reads: its number, or its id's.
  std::int32_t itemOf(const LuaExpression& call);
  std::optional<std::int64_t> mapNumber(const LuaExpression& call, std::string_view id);
  // The IF entry of one test; `negated` flips it.
  std::optional<Condition> test(const LuaExpression& expression, Combine combine);
  std::optional<TestRead> storyTest(const LuaExpression& read, bool negated);
  std::optional<TestRead> comparedRead(const LuaExpression& read, bool negated);
  std::optional<TestRead> comparedSpecies(const LuaExpression& read, bool negated);
  std::int32_t onlyNumber(const LuaExpression& call);

  LiftErrors* errors_;
  ModuleNumbers numbers_;
};

} // namespace dwe::formats::script::lua
