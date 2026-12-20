#include <string>

#include "scripting/LuaChecks.hpp"
#include "scripting/ScriptLimits.hpp"
#include "scripting/ScriptedDocument.hpp"
#include "scripting/UiApiBindings.hpp"

namespace dwe::ui::scripting {

void bindHooks(sol::environment& environment, ScriptedDocument& document) {
  sol::state_view lua{environment.lua_state()};
  sol::table hooks = lua.create_table();
  const Rml::ObserverPtr<Rml::Element> owner = document.GetObserverPtr();
  // hooks.on(event, handler): handler(event_table, document) runs each time the UI API fires the
  // event (apps/docs/modding/ui-api.md). The table holds `version`, the version of the event's
  // table, and the event's fields.
  hooks["on"] = [owner](std::string_view event, sol::stack_object handler, sol::this_state lua) {
    checkName(lua, event);
    if (handler.get_type() != sol::type::function) {
      raise(lua, "hooks.on takes an event name and a function");
    }
    auto* scripted = dynamic_cast<ScriptedDocument*>(owner.get());
    if (scripted == nullptr) {
      return;
    }
    if (!scripted->addHook(event, sol::reference{lua, handler.stack_index()})) {
      raise(lua, "too many hooks: a document may register 64 handlers");
    }
  };
  hooks["off"] = [owner](std::string_view event, sol::stack_object handler, sol::this_state lua) {
    checkName(lua, event);
    auto* scripted = dynamic_cast<ScriptedDocument*>(owner.get());
    if (scripted != nullptr && handler.get_type() == sol::type::function) {
      scripted->removeHook(event, sol::reference{lua, handler.stack_index()});
    }
  };
  environment[std::string{HooksTable}] = hooks;
}

} // namespace dwe::ui::scripting
