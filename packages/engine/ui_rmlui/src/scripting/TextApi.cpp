#include <LocalizationCatalog.hpp>
#include <LocalizationTextCase.hpp>

#include <array>
#include <span>
#include <string>
#include <vector>

#include "scripting/LuaChecks.hpp"
#include "scripting/LuaPush.hpp"
#include "scripting/ScriptLimits.hpp"
#include "scripting/UiApiBindings.hpp"

namespace dwe::ui::scripting {
namespace {

// A placeholder value of t() as Lua holds it: a view into one of Lua's strings, or a number.
struct LuaTextArgument {
  std::string_view name;
  std::string_view text;
  double number = 0.0;
  bool isNumber = false;
};

using LuaTextArguments = std::array<LuaTextArgument, MaxTextArguments>;

// Reads the placeholder value on top of the stack, with its name below it.
void readTextArgument(lua_State* state, LuaTextArgument& argument) {
  std::size_t length = 0;
  const char* name = lua_tolstring(state, -2, &length);
  argument.name = {name, length};
  checkName(state, argument.name);
  argument.isNumber = lua_type(state, -1) == LUA_TNUMBER;
  if (argument.isNumber) {
    argument.number = lua_tonumber(state, -1);
  } else {
    const char* text = lua_tolstring(state, -1, &length);
    argument.text = {text, length};
    checkText(state, argument.text);
  }
}

// Reads the table of placeholder values at a stack index: its entries with a string key and a
// string or number value. Only plain values are alive here, because the checks raise Lua errors.
std::size_t readTextArguments(lua_State* state, int index, LuaTextArguments& arguments) {
  if (lua_type(state, index) != LUA_TTABLE) {
    return 0;
  }
  luaL_checkstack(state, 2, "too many nested calls");
  std::size_t count = 0;
  lua_pushnil(state);
  while (lua_next(state, index) != 0) {
    const int value = lua_type(state, -1);
    if (lua_type(state, -2) == LUA_TSTRING && (value == LUA_TSTRING || value == LUA_TNUMBER)) {
      if (count == arguments.size()) {
        raise(state, "too many placeholder values");
      }
      readTextArgument(state, arguments.at(count++));
    }
    lua_pop(state, 1);
  }
  return count;
}

std::vector<localization::TextArgument> textArgumentsOf(std::span<const LuaTextArgument> read) {
  std::vector<localization::TextArgument> arguments;
  arguments.reserve(read.size());
  for (const LuaTextArgument& argument : read) {
    arguments.push_back({.name = argument.name,
                         .value = argument.isNumber ? localization::numberText(argument.number)
                                                    : std::string{argument.text}});
  }
  return arguments;
}

std::string languageOr(const sol::optional<std::string_view>& language) {
  if (language) {
    return std::string{*language};
  }
  const localization::Catalog* catalog = localization::catalogInUse();
  return catalog != nullptr ? catalog->language() : std::string{};
}

} // namespace

void bindText(sol::state& state, sol::table& api, const ScriptHost& host) {
  // The case of a text in a language: the one given, else the player's.
  api["upper"] = [](std::string_view text, sol::optional<std::string_view> language) {
    return localization::upperCase(text, languageOr(language));
  };
  api["lower"] = [](std::string_view text, sol::optional<std::string_view> language) {
    return localization::lowerCase(text, languageOr(language));
  };
  // The key is argument 1 and the table of placeholder values, if any, argument 2.
  state[std::string{TextFunction}] = [&host](std::string_view key, sol::this_state lua) {
    checkName(lua, key);
    LuaTextArguments read{};
    const std::size_t count = readTextArguments(lua, 2, read);
    return result(lua, [&] {
      return host.text(key, textArgumentsOf(std::span<const LuaTextArgument>{read}.first(count)));
    });
  };
}

} // namespace dwe::ui::scripting
