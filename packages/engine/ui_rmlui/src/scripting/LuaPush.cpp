#include "scripting/LuaPush.hpp"

#include <ScriptLuaStack.hpp>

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

// A text is pushed from where it is: a Lua error raised while pushing (out of memory) must not
// leave a copy of it behind.
void pushOne(lua_State* state, const UiValue& value) {
  if (const auto* text = std::get_if<std::string>(&value)) {
    pushOne(state, *text);
  } else if (const auto* flag = std::get_if<bool>(&value)) {
    script::pushApiValue(state, *flag);
  } else if (const auto* number = std::get_if<double>(&value)) {
    script::pushApiValue(state, *number);
  } else {
    lua_pushnil(state);
  }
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
