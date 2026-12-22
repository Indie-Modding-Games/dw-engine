#include <ScriptLuaStack.hpp>

#include <doctest/doctest.h>
#include <sol/sol.hpp>

#include <cstdint>
#include <string>
#include <variant>

#include "script_test_support.hpp"

using namespace dwe;

TEST_CASE("a value the engine pushes reads back plain, a number as a double") {
  using Plain = std::variant<std::monostate, bool, double, std::string>;
  auto vm = script::testing::makeVm();
  const script::ScriptCall scope{*vm};
  lua_State* state = scope.lua().lua_state();
  const auto back = [state](const script::ApiValue& value) {
    script::pushApiValue(state, value);
    Plain read = script::plainValueAt(state, -1);
    lua_pop(state, 1);
    return read;
  };
  CHECK(back(true) == Plain{true});
  CHECK(back(std::int64_t{7}) == Plain{7.0});
  CHECK(back(1.5) == Plain{1.5});
  CHECK(back(std::string{"a\0b", 3}) == Plain{std::string{"a\0b", 3}});
  CHECK(back({}) == Plain{});
  lua_newtable(state);
  CHECK(script::plainValueAt(state, -1) == Plain{});
  lua_pop(state, 1);
}
