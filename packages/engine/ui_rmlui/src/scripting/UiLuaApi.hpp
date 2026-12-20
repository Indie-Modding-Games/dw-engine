#pragma once

#include <ScriptVm.hpp>
#include <UiValue.hpp>
#include <VirtualFileSystem.hpp>

#include <sol/sol.hpp>

#include <span>
#include <string>

#include "scripting/AddonSandbox.hpp"
#include "scripting/ScriptHost.hpp"
#include "scripting/UiApiScripts.hpp"

namespace dwe::ui {

// The UI's Lua API in the UI's ScriptVm: the `ui` table, the text function t, the Element and Event
// types (bound once, for every document), each document's ui.layout and the addons' sandbox, and
// the API's own Lua (UiApiScripts).
class UiLuaApi {
public:
  // Binds the API into the VM's globals; vm must outlive this.
  UiLuaApi(script::ScriptVm& vm, ScriptHost host);

  UiLuaApi(const UiLuaApi&) = delete;
  UiLuaApi& operator=(const UiLuaApi&) = delete;
  UiLuaApi(UiLuaApi&&) = delete;
  UiLuaApi& operator=(UiLuaApi&&) = delete;
  ~UiLuaApi() = default;

  // Gives a document's copy of `ui` its layout(option) function, which reads the options the skin
  // sets on that screen.
  void bindLayout(sol::environment& environment, const std::string& screen);

  // An addon's document (CodeTrust::sandboxed): see AddonSandbox.
  void sandbox(sol::environment& environment);

  // Runs the UI API's Lua (UiApiScripts::load).
  void loadApi(const assets::VirtualFileSystem& files);

  // The event sources the API's Lua declared.
  [[nodiscard]] std::span<const UiEventSource> eventSources() const {
    return scripts_.eventSources();
  }

private:
  script::ScriptVm* vm_;
  ScriptHost host_;
  AddonSandbox addons_{host_};
  UiApiScripts scripts_;
};

} // namespace dwe::ui
