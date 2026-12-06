#include "scripting/UiApiScripts.hpp"

#include <CoreLog.hpp>
#include <ScriptEngineCode.hpp>

#include <sol/sol.hpp>

#include <algorithm>

#include "scripting/LuaChecks.hpp"
#include "scripting/LuaPush.hpp"
#include "scripting/ScriptLimits.hpp"

namespace dwe::ui {
namespace {

// The names of the global tables now.
std::vector<std::string> globalTables(script::ScriptVm& vm) {
  const script::ScriptCall scope{vm};
  lua_State* state = scope.lua().lua_state();
  std::vector<std::string> names;
  lua_pushglobaltable(state);
  lua_pushnil(state);
  while (lua_next(state, -2) != 0) {
    if (lua_type(state, -2) == LUA_TSTRING && lua_type(state, -1) == LUA_TTABLE) {
      names.emplace_back(lua_tostring(state, -2));
    }
    lua_pop(state, 1);
  }
  lua_pop(state, 1);
  return names;
}

std::vector<assets::AssetId> apiScripts(const assets::VirtualFileSystem& files) {
  std::vector<assets::AssetId> scripts;
  for (const assets::AssetId& id : files.ids()) {
    if (id.str().starts_with(ApiFolder)) {
      scripts.push_back(id);
    }
  }
  std::ranges::sort(scripts, {}, &assets::AssetId::str);
  return scripts;
}

} // namespace

void UiApiScripts::load(script::ScriptVm& vm, const assets::VirtualFileSystem& files) {
  {
    const script::ScriptCall scope{vm};
    scope.lua()["event_source"] = [this](std::string_view setting, std::string_view event,
                                         sol::stack_object when, sol::this_state lua) {
      scripting::checkName(lua, setting);
      scripting::checkName(lua, event);
      UiEventSource source{.setting = std::string{setting}, .event = std::string{event}};
      if (when.valid() && when.get_type() != sol::type::lua_nil) {
        source.when = scripting::toUiValue(when);
      }
      eventSources_.push_back(std::move(source));
    };
  }
  const std::vector<std::string> before = globalTables(vm);
  runScripts(vm, files);
  for (std::string& name : globalTables(vm)) {
    if (!std::ranges::contains(before, name) && !std::ranges::contains(namespaces_, name)) {
      namespaces_.push_back(std::move(name));
    }
  }
  const script::ScriptCall scope{vm};
  scope.lua()["event_source"] = sol::lua_nil;
}

void UiApiScripts::runScripts(script::ScriptVm& vm, const assets::VirtualFileSystem& files) {
  for (const assets::AssetId& id : apiScripts(files)) {
    if (auto trusted = script::checkEngineScript(files, id); !trusted) {
      core::logError("ui api {}: {}", id.str(), trusted.error().message);
      continue;
    }
    if (auto ran = vm.runAsset(files, id); !ran) {
      core::logError("ui api {}: {}", id.str(), ran.error().message);
    }
  }
}

} // namespace dwe::ui
