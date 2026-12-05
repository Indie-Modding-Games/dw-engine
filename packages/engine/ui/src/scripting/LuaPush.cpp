#include "scripting/LuaPush.hpp"

#include <type_traits>
#include <variant>

namespace dwe::ui::scripting {

void pushOne(lua_State* state, const std::string& text) {
  lua_pushlstring(state, text.data(), text.size());
}

void pushOne(lua_State* state, const std::optional<std::string>& text) {
  if (text) {
    pushOne(state, *text);
  } else {
    lua_pushnil(state);
  }
}

void pushOne(lua_State* state, const LuaElement& element) {
  if (element.element) {
    sol::stack::push(state, element);
  } else {
    lua_pushnil(state);
  }
}

void pushOne(lua_State* state, const UiValue& value) {
  std::visit(
      [state](const auto& held) {
        using Held = std::decay_t<decltype(held)>;
        if constexpr (std::is_same_v<Held, std::monostate>) {
          lua_pushnil(state);
        } else if constexpr (std::is_same_v<Held, bool>) {
          lua_pushboolean(state, held ? 1 : 0);
        } else if constexpr (std::is_same_v<Held, double>) {
          lua_pushnumber(state, held);
        } else {
          pushOne(state, held);
        }
      },
      value);
}

void pushOne(lua_State* state, const std::vector<std::string>& texts) {
  lua_createtable(state, static_cast<int>(texts.size()), 0);
  for (std::size_t i = 0; i < texts.size(); ++i) {
    pushOne(state, texts[i]);
    lua_rawseti(state, -2, static_cast<lua_Integer>(i) + 1);
  }
}

UiValue toUiValue(const sol::stack_object& value) {
  switch (value.get_type()) {
  case sol::type::boolean:
    return value.as<bool>();
  case sol::type::number:
    return value.as<double>();
  case sol::type::string:
    return std::string{value.as<std::string_view>()};
  default:
    return std::monostate{};
  }
}

} // namespace dwe::ui::scripting
