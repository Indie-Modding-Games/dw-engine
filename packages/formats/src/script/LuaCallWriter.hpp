#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "LuaAst.hpp"
#include "LuaValues.hpp"

// The functions with parameters of a module, written out for the walks, which know no values: each
// call of one becomes a call of a function without parameters, its body with the call's values in
// their place and what they settle (sums, comparisons, ifs) worked out. The ifs that test a choice
// more than once get an arm for each option, and a condition that is no chain of tests is split.
namespace dwe::formats::script::lua {

class CallWriter {
public:
  explicit CallWriter(LiftErrors& errors) : errors_(&errors) {}

  void write(LuaBlock& chunk);

private:
  using Values = std::map<std::string, LuaExpression, std::less<>>;
  struct PendingCall {
    std::string name;
    const LuaStatement* function = nullptr;
    Values values;
  };

  LuaBlock block(const LuaBlock& statements, Values values);
  void statement(const LuaStatement& source, const Values& values, LuaBlock& out);
  void ifStatement(const LuaStatement& source, const Values& values, LuaBlock& out);
  LuaStatement choice(std::span<const LuaStatement> statements, const Values& values);
  LuaStatement armsByValue(std::span<const LuaStatement> arms, std::string_view variable,
                           std::int64_t count, const Values& values);
  LuaExpression expression(const LuaExpression& source, const Values& values);
  void call(LuaExpression& call);

  LiftErrors* errors_;
  std::map<std::string, LuaStatement, std::less<>> functions_;
  std::set<std::string, std::less<>> written_;
  std::vector<PendingCall> pending_;
  // How many names took a value so far: what no value reached stays as it was written.
  std::size_t placed_ = 0;
};

} // namespace dwe::formats::script::lua
