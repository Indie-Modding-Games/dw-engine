#pragma once

#include <dwe/formats/script/disassembly.hpp>
#include <dwe/formats/script/script_listing.hpp>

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

// The calls of the story API in a module: the op a call statement runs and the IF entries of an
// if's condition.
class StoryCalls {
public:
  StoryCalls(LiftErrors& errors, std::span<const std::string> species)
      : errors_(&errors), species_(species) {}

  // The instruction of a call of the story API.
  std::optional<ListingInstruction> instruction(const LuaExpression& call);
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
  };

  std::optional<std::int64_t> operandValue(const LuaExpression& call, std::size_t index,
                                           ArgumentKind kind);
  [[nodiscard]] std::int64_t speciesNumber(std::string_view id) const;
  // The IF entry of one test; `negated` flips it.
  std::optional<Condition> test(const LuaExpression& expression, Combine combine);
  std::optional<TestRead> storyTest(const LuaExpression& read, bool negated);
  std::optional<TestRead> comparedRead(const LuaExpression& read, bool negated);
  std::int32_t onlyNumber(const LuaExpression& call);

  LiftErrors* errors_;
  std::span<const std::string> species_;
};

} // namespace dwe::formats::script::lua
