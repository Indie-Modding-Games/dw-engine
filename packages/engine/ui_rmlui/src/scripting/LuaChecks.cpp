#include "scripting/LuaChecks.hpp"

#include <algorithm>
#include <cctype>
#include <utility>

#include "scripting/ScriptLimits.hpp"

namespace dwe::ui::scripting {
namespace {

constexpr std::string_view EventAttributePrefix = "on";

} // namespace

void raise(lua_State* state, const char* message) {
  luaL_where(state, 1);
  lua_pushstring(state, message);
  lua_concat(state, 2);
  lua_error(state);
  std::unreachable();
}

void raiseRefusedCommand(lua_State* state, std::string_view name) {
  luaL_where(state, 1);
  lua_pushstring(state, "an addon may not send ");
  lua_pushlstring(state, name.data(), name.size());
  lua_pushstring(state, ": the game takes only its declared commands from addons");
  lua_concat(state, 4);
  lua_error(state);
  std::unreachable();
}

void checkName(lua_State* state, std::string_view name) {
  if (name.size() > MaxScriptName) {
    raise(state, "the name is too long");
  }
}

void checkText(lua_State* state, std::string_view text) {
  if (text.size() > MaxScriptText) {
    raise(state, "the text is too long");
  }
}

bool isEventAttribute(std::string_view name) {
  return name.size() >= EventAttributePrefix.size() &&
         std::ranges::equal(
             name.substr(0, EventAttributePrefix.size()), EventAttributePrefix,
             [](char a, char b) { return std::tolower(static_cast<unsigned char>(a)) == b; });
}

} // namespace dwe::ui::scripting
