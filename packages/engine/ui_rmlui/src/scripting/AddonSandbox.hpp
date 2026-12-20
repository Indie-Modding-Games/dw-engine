#pragma once

#include <ScriptVm.hpp>

#include <sol/sol.hpp>

#include <span>
#include <string>

#include "scripting/ScriptHost.hpp"

namespace dwe::ui {

// What an addon's document (CodeTrust::sandboxed) may do: its ui.send takes only the commands the
// game allows addons (ScriptHost::addonCommand) and raises on any other. Its copies of the UI API's
// namespaces call the API's functions as an addon: whatever those send goes through the same
// filter, though they send with the global ui.send.
class AddonSandbox {
public:
  // host must outlive this.
  explicit AddonSandbox(const ScriptHost& host) : host_{&host} {}

  // Sandboxes an addon's document environment, whose copies of the API's namespaces are named.
  void apply(script::ScriptVm& vm, sol::environment& environment,
             std::span<const std::string> namespaces);

  // Whether an API function an addon called is running: the global ui.send then filters as an
  // addon's.
  [[nodiscard]] bool callingAsAddon() const { return runningCalls_ > 0; }

private:
  // Makes each function of the table on top of the stack a call as the addon.
  void wrapFunctions(lua_State* state);

  // A sandboxed copy of an API function (upvalue 1 the function, 2 this): runs it as an addon.
  static int callApiAsAddon(lua_State* state);

  const ScriptHost* host_;
  // How many API functions an addon called are running.
  int runningCalls_ = 0;
};

} // namespace dwe::ui
