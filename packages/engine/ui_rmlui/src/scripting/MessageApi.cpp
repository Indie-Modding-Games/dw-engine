#include <string>

#include "scripting/AddonSandbox.hpp"
#include "scripting/LuaChecks.hpp"
#include "scripting/LuaPush.hpp"
#include "scripting/UiApiBindings.hpp"

namespace dwe::ui::scripting {
namespace {

void checkValue(lua_State* state, const sol::stack_object& value) {
  if (value.get_type() == sol::type::string) {
    checkText(state, value.as<std::string_view>());
  }
}

} // namespace

void sendCommand(lua_State* state, const ScriptHost& host, std::string_view name,
                 const sol::stack_object& value, bool asAddon) {
  checkName(state, name);
  if (asAddon && (!host.addonCommand || !host.addonCommand(name))) {
    raiseRefusedCommand(state, name);
  }
  checkValue(state, value);
  const SendResult sent =
      host.send(UiCommand{.name = std::string{name}, .value = toUiValue(value)}, asAddon);
  if (sent == SendResult::Refused) {
    raiseRefusedCommand(state, name);
  }
  if (sent == SendResult::Full) {
    raise(state, "too many commands: the game takes them once per frame");
  }
}

void bindMessages(sol::table& api, const ScriptHost& host, const AddonSandbox& addons) {
  // An API function an addon called (AddonSandbox) sends as the addon.
  api["send"] = [&host, &addons](std::string_view name, sol::stack_object value,
                                 sol::this_state lua) {
    sendCommand(lua, host, name, value, addons.callingAsAddon());
  };
  api["report"] = [&host](std::string_view name, sol::stack_object value, sol::this_state lua) {
    checkName(lua, name);
    checkValue(lua, value);
    if (!host.report(UiCommand{.name = std::string{name}, .value = toUiValue(value)})) {
      raise(lua, "too many reported names");
    }
  };
}

} // namespace dwe::ui::scripting
