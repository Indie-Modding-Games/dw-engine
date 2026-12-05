#include "scripting/UiLuaApi.hpp"

#include <utility>

#include "scripting/LuaValues.hpp"
#include "scripting/ScriptLimits.hpp"
#include "scripting/UiApiBindings.hpp"

namespace dwe::ui {

UiLuaApi::UiLuaApi(script::ScriptVm& vm, ScriptHost host) : vm_{&vm}, host_{std::move(host)} {
  const script::ScriptCall scope{*vm_};
  sol::state& state = scope.lua();
  scripting::bindElementType(state, host_);
  scripting::bindEventType(state);
  sol::table api = state.create_named_table(std::string{UiTable});
  scripting::bindMessages(api, host_, addons_);
  scripting::bindSettings(api, host_);
  scripting::bindText(state, api, host_);
  scripting::bindDocuments(api, host_);
}

void UiLuaApi::bindLayout(sol::environment& environment, const std::string& screen) {
  scripting::bindLayout(environment, host_, screen);
}

void UiLuaApi::sandbox(sol::environment& environment) {
  addons_.apply(*vm_, environment, scripts_.namespaces());
}

void UiLuaApi::loadApi(const assets::VirtualFileSystem& files) {
  scripts_.load(*vm_, files);
}

} // namespace dwe::ui
