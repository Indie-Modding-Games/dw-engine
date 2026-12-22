#include <ScriptLuaStack.hpp>
#include <lua.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <type_traits>
#include <variant>

namespace dwe::script {

void pushApiValue(lua_State* state, const ApiValue& value) {
  std::visit(
      [state](const auto& held) {
        using Held = std::decay_t<decltype(held)>;
        if constexpr (std::is_same_v<Held, std::monostate>) {
          lua_pushnil(state);
        } else if constexpr (std::is_same_v<Held, bool>) {
          lua_pushboolean(state, held ? 1 : 0);
        } else if constexpr (std::is_same_v<Held, std::int64_t>) {
          lua_pushinteger(state, static_cast<lua_Integer>(held));
        } else if constexpr (std::is_same_v<Held, double>) {
          lua_pushnumber(state, static_cast<lua_Number>(held));
        } else {
          lua_pushlstring(state, held.data(), held.size());
        }
      },
      value);
}

std::variant<std::monostate, bool, double, std::string> plainValueAt(lua_State* state, int index) {
  switch (lua_type(state, index)) {
  case LUA_TBOOLEAN:
    return lua_toboolean(state, index) != 0;
  case LUA_TNUMBER:
    return static_cast<double>(lua_tonumber(state, index));
  case LUA_TSTRING: {
    std::size_t size = 0;
    const char* text = lua_tolstring(state, index, &size);
    return std::string{text, size};
  }
  default:
    return std::monostate{};
  }
}

void copyTopTable(lua_State* state) {
  const int library = lua_gettop(state);
  lua_newtable(state);
  lua_pushnil(state);
  while (lua_next(state, library) != 0) {
    lua_pushvalue(state, -2);
    lua_insert(state, -2);
    lua_rawset(state, library + 1);
  }
  lua_remove(state, library);
}

} // namespace dwe::script
