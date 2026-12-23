#include "scripting/LuaChecks.hpp"
#include "scripting/LuaPush.hpp"
#include "scripting/ScriptLimits.hpp"
#include "scripting/UiApiBindings.hpp"

namespace dwe::ui::scripting {

void bindSettings(sol::table& api, const ScriptHost& host) {
  api["setting"] = [&host](std::string_view name, sol::this_state lua) {
    checkName(lua, name);
    return result(lua, [&] { return host.setting(name); });
  };
  api["prompt"] = [&host](std::string_view action, sol::this_state lua) {
    checkName(lua, action);
    return result(lua, [&] { return host.prompt(action); });
  };
  api["languages"] = [&host](sol::this_state lua) {
    return result(lua, [&] { return host.texts->languages(); });
  };
  api["skins"] = [&host](sol::this_state lua) { return result(lua, [&] { return host.skins(); }); };
  api["skin_name_key"] = [&host](std::string_view id, sol::this_state lua) {
    checkName(lua, id);
    return result(lua, [&] { return host.skinNameKey(id); });
  };
  api["device"] = [&host](sol::this_state lua) {
    return result(lua, [&] { return host.device(); });
  };
  api["gamepad_family"] = [&host](sol::this_state lua) {
    return result(lua, [&] { return host.gamepadFamily(); });
  };
  api["frames"] = [&host](sol::this_state lua) {
    return result(lua, [&] { return host.framesDrawn(); });
  };
  // The API's own files belong to no document, so they name the screen.
  api["layout"] = [&host](std::string_view option, std::string_view screen, sol::this_state lua) {
    checkName(lua, option);
    checkName(lua, screen);
    return result(lua, [&] { return host.layout(screen, option); });
  };
}

void bindLayout(sol::environment& environment, const ScriptHost& host, const std::string& screen) {
  sol::table api = environment[std::string{UiTable}];
  // ui.layout(option): the value the skin gives the option on this document's screen, or nil.
  api["layout"] = [&host, screen](std::string_view option, sol::this_state lua) {
    checkName(lua, option);
    return result(lua, [&] { return host.layout(screen, option); });
  };
}

} // namespace dwe::ui::scripting
